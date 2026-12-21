// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/co.h"
#include "co/flag.h"
#include <algorithm>
#include <cstdio>
#include <queue>
#include <vector>
#include <utility>

namespace {
void checkpoint(int n, const char* phase) {
    std::fprintf(stderr, "schedulers=%d phase=%s\n", n, phase);
    std::fflush(stderr);
}

void run(int n, void (*scenario)(int)) {
    checkpoint(n, "configure");
    REQUIRE(flag::set_value("co_sched_num", n == 1 ? "1" : "4"));
    char app[] = "api_tests";
    char* argv[] = {app, nullptr};
    flag::parse(1, argv, true);
    REQUIRE(co::sched_num() == n);
    CHECK(co::sched_id() == -1);
    CHECK(co::coroutine_id() == -1);
    checkpoint(n, "started");
    scenario(n);
    checkpoint(n, "verified");
}

void messages(int n) {
    constexpr int producers = 64;
    co::event ready;
    co::mutex lock;
    co::wait_group done(producers + 1);
    std::queue<int> queue;
    std::vector<int> received;
    bool valid = true;
    co::go([&, done] {
        // tag::drain[]
        while (received.size() < producers) {
            if (!ready.wait(3000)) break;
            co::mutex_guard guard(lock);
            while (!queue.empty()) {
                received.push_back(queue.front());
                queue.pop();
            }
        }
        // end::drain[]
        done.done();
    });
    for (int id = 0; id < producers; ++id) {
        co::go([&, done, id] {
            {
                co::mutex_guard guard(lock);
                valid = valid && co::sched_id() >= 0 && co::sched_id() < n
                              && co::coroutine_id() >= 0;
                queue.push(id);
            }
            ready.notify_one();
            done.done();
        });
    }
    checkpoint(n, "sent-64-waiting-for-drain");
    done.wait();
    CHECK(valid);
    CHECK(queue.empty());
    REQUIRE(received.size() == producers);
    std::sort(received.begin(), received.end());
    for (int i = 0; i < producers; ++i) CHECK(received[i] == i);
}

void switching(int n) {
    co::wait_group done(2);
    bool same = false, timer = false, timed_out = false;
    co::go([&, done] {
        auto* current = co::coroutine();
        const int scheduler = co::sched_id();
        checkpoint(n, "queue-resume");
        co::go([current, done] {
            co::resume(current);
            done.done();
        });
        co::yield();
        same = current && current == co::coroutine() && scheduler == co::sched_id() && !co::timeout();
        checkpoint(n, "timer");
        co::add_timer(15);
        co::yield();
        timer = co::timeout();
        checkpoint(n, "empty-event");
        co::event empty;
        timed_out = !empty.wait(20);
        done.done();
    });
    done.wait();
    CHECK(same);
    CHECK(timer);
    CHECK(timed_out);
}

int created = 0, destroyed = 0;
void reuse(int n) {
    co::wait_group done(1);
    bool returned = false;
    co::go([&, done] {
        {
            co::pool pool([]() -> void* { ++created; return new int(0); },
                          [](void* p) { ++destroyed; delete static_cast<int*>(p); }, 1);
            int* address;
            {
                co::pool_guard<int> a(pool);
                address = a.get();
                *a = 23;
            }
            checkpoint(n, "second-checkout");
            co::pool_guard<int> b(pool);
            returned = b.get() == address && *b == 23;
        }
        done.done();
    });
    done.wait();
    CHECK(returned);
    CHECK(created == 1);
    CHECK(destroyed == 1);
}
}

TEST_CASE("[contract][coroutines] all messages arrive once schedulers=1") {
    run(1, messages);
}

TEST_CASE("[contract][coroutines] all messages arrive once schedulers=4") {
    run(4, messages);
}

TEST_CASE("[characterization][coroutines] explicit wake and timer have distinct outcomes schedulers=1") {
    run(1, switching);
}

TEST_CASE("[characterization][coroutines] explicit wake and timer have distinct outcomes schedulers=4") {
    run(4, switching);
}

TEST_CASE("[contract][coroutines] guards return resources to their scheduler schedulers=1") {
    run(1, reuse);
}

TEST_CASE("[contract][coroutines] guards return resources to their scheduler schedulers=4") {
    run(4, reuse);
}

TEST_CASE("[contract][coroutines] four consecutive batches reuse one scheduler") {
    run(1, [](int n) {
        for (int i = 0; i < 4; ++i) {
            CAPTURE(i);
            messages(n);
        }
    });
}

TEST_CASE("[contract][coroutines] four consecutive batches reuse four schedulers") {
    run(4, [](int n) {
        for (int i = 0; i < 4; ++i) {
            CAPTURE(i);
            messages(n);
        }
    });
}

TEST_CASE("[contract][coroutines] copied mutex and event share state across suspension") {
    run(1, [](int) {
        co::wait_group done;
        done.add(1);
        bool locked = false, delivered = false, expired = false, local_stack = false;
        co::go([&, done] {
            co::mutex m;
            auto alias = m;
            m.lock();
            const bool busy = !alias.try_lock();
            m.unlock();
            if (alias.try_lock()) {
                locked = busy;
                alias.unlock();
            }
            int marker = 0;
            local_stack = co::sched() && co::on_stack(&marker);
            co::event gate(true, false);
            auto copy = gate;
            copy.notify_all();
            delivered = gate.wait(200);
            copy.reset();
            expired = !gate.wait(20);
            done.done();
        });
        done.wait();
        CHECK(locked);
        CHECK(local_stack);
        CHECK(delivered);
        CHECK(expired);
    });
}

namespace {
struct Dispatch {
    co::wait_group finished{2};
    int pointer_calls = 0, closure_calls = 0;
    bool pointer_context = false, closure_context = false;
};

Dispatch* dispatch = nullptr;

bool in_coroutine() {
    co::coro_t* current = co::coroutine();
    co::sched_t* scheduler = co::sched();
    return current && scheduler;
}

void plain_task() {
    auto done = dispatch->finished;
    ++dispatch->pointer_calls;
    dispatch->pointer_context = in_coroutine();
    done.done();
}

int tokens_created = 0, tokens_destroyed = 0;

void* create_token() { return new int(++tokens_created); }
void destroy_token(void* p) {
    ++tokens_destroyed;
    delete static_cast<int*>(p);
}
}

TEST_CASE("[contract][coroutines] plain and wrapped tasks each run in a coroutine") {
    run(1, [](int) {
        Dispatch state;
        dispatch = &state;
        CHECK(co::sched() == nullptr);
        co::once_closure work([&state, done = state.finished] {
            ++state.closure_calls;
            state.closure_context = in_coroutine();
            done.done();
        });
        co::go(std::move(work));
        co::go(&plain_task);
        state.finished.wait();
        dispatch = nullptr;
        CHECK(state.pointer_calls == 1);
        CHECK(state.closure_calls == 1);
        CHECK(state.pointer_context);
        CHECK(state.closure_context);
        CHECK(co::sched() == nullptr);
    });
}

TEST_CASE("[contract][coroutines] sleeping yields the only scheduler to a ready peer") {
    run(1, [](int) {
        co::event waiting, start;
        co::wait_group done(2);
        std::vector<int> order;
        co::go([&, done] {
            waiting.notify_one();
            start.wait();
            order.push_back(2);
            done.done();
        });
        co::go([&, done] {
            waiting.wait();
            order.push_back(1);
            start.notify_one();
            co::sleep(80);
            order.push_back(3);
            done.done();
        });
        done.wait();
        const std::vector<int> expected{1, 2, 3};
        CHECK(order == expected);
    });
}

TEST_CASE("[contract][coroutines] a guard on a moved mutex excludes a peer until scope exit") {
    run(1, [](int) {
        co::mutex source;
        auto alias = source;
        co::mutex owner(std::move(source));
        co::event locked, tried, released;
        co::wait_group done(2);
        bool during = false, after = false;
        co::go([&, done] {
            {
                co::mutex_guard guard(owner);
                locked.notify_one();
                tried.wait();
            }
            released.notify_one();
            done.done();
        });
        co::go([&, done] {
            locked.wait();
            during = alias.try_lock();
            if (during) alias.unlock();
            tried.notify_one();
            released.wait();
            after = alias.try_lock();
            if (after) alias.unlock();
            done.done();
        });
        done.wait();
        CHECK_FALSE(during);
        CHECK(after);
    });
}

TEST_CASE("[contract][coroutines] moved events retain reset mode across a blocking wait") {
    run(1, [](int) {
        for (bool manual : {false, true}) {
            for (bool initial : {false, true}) {
                CAPTURE(manual);
                CAPTURE(initial);
                co::event source(manual, initial);
                auto alias = source;
                co::event owner(std::move(source));
                CHECK(owner.wait(10) == initial);
                CHECK(alias.wait(10) == (initial && manual));
                alias.reset();
                co::event entered;
                co::wait_group done(2);
                bool resumed = false;
                co::go([&, done] {
                    entered.notify_one();
                    owner.wait();
                    resumed = true;
                    done.done();
                });
                co::go([&, done] {
                    entered.wait();
                    alias.notify_one();
                    done.done();
                });
                done.wait();
                CHECK(resumed);
                CHECK(owner.wait(10) == manual);
                owner.reset();
                CHECK_FALSE(alias.wait(10));
            }
        }
    });
}

TEST_CASE("[contract][coroutines] group copies and moves share both worker completions") {
    run(1, [](int) {
        co::wait_group zero;
        zero.wait();
        zero.add(2);
        co::wait_group counted(2);
        for (const auto* group : {&zero, &counted}) {
            auto copy = *group;
            co::wait_group moved(std::move(copy));
            co::event first, waiting;
            co::wait_group finished(3);
            int a = 0, b = 0, observed = 0;
            co::go([&, group, finished] {
                waiting.notify_one();
                group->wait();
                observed = a + b;
                finished.done();
            });
            co::go([&, group, finished] {
                waiting.wait();
                a = 17;
                group->done();
                first.notify_one();
                finished.done();
            });
            co::go([&, finished] {
                first.wait();
                co::sleep(20);
                b = 25;
                moved.done();
                finished.done();
            });
            finished.wait();
            CHECK(observed == 42);
            CHECK(a == 17);
            CHECK(b == 25);
        }
    });
}

TEST_CASE("[contract][coroutines] pool copies share tokens and release overflow and retained items") {
    run(1, [](int) {
        co::wait_group done(1);
        bool empty = false, transferred = false, reused = false;
        int at_capacity = 0, at_exit = 0;
        tokens_created = tokens_destroyed = 0;
        co::go([&, done] {
            int token = 7;
            auto owner = [&] {
                co::pool source;
                empty = source.pop() == nullptr;
                source.push(&token);
                auto copy = source;
                return co::pool(std::move(copy));
            }();
            transferred = owner.pop() == &token;
            {
                co::pool::create_cb_t create = &create_token;
                co::pool::destroy_cb_t destroy = &destroy_token;
                co::pool pool(create, destroy, 1);
                auto alias = pool;
                void* a = pool.pop();
                void* b = alias.pop();
                alias.push(a);
                void* same = pool.pop();
                reused = a && a == same && a != b;
                pool.push(same);
                alias.push(b);
                at_capacity = tokens_destroyed;
            }
            at_exit = tokens_destroyed;
            done.done();
        });
        done.wait();
        CHECK(empty);
        CHECK(transferred);
        CHECK(reused);
        CHECK(tokens_created == 2);
        CHECK(at_capacity == 1);
        CHECK(at_exit == 2);
    });
}

TEST_CASE("[contract][coroutines] pointer pool guard returns the mutated token") {
    run(1, [](int) {
        struct Token { int value = 0; };
        co::wait_group done(1);
        bool empty = false, live = false, returned = false;
        co::go([&, done] {
            Token item, other;
            co::pool pool;
            {
                co::pool_guard<Token> guard(&pool);
                empty = !guard && guard == nullptr && guard != &item;
            }
            pool.push(&item);
            {
                co::pool_guard<Token> guard(&pool);
                live = guard && guard == &item && guard != &other;
                if (guard) guard->value = 23;
            }
            returned = pool.pop() == &item && item.value == 23;
            done.done();
        });
        done.wait();
        CHECK(empty);
        CHECK(live);
        CHECK(returned);
    });
}

TEST_CASE("[regression][coroutines] scheduling consumes the source once closure") {
    run(1, [](int) {
        co::event start;
        co::wait_group done(1);
        int result = 0;
        {
            co::once_closure task([start, done, &result] {
                if (start.wait(3000)) result = 42;
                done.done();
            });
            co::go(std::move(task));
            CHECK_FALSE(task);
        }
        start.notify_one();
        done.wait();
        CHECK(result == 42);
    });
}
