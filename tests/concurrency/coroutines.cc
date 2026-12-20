// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/co.h"
#include "co/flag.h"
#include <algorithm>
#include <cstdio>
#include <queue>
#include <vector>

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
