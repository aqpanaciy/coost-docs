// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/atomic.h"
#include "co/tasked.h"
#include "co/thread.h"
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <utility>

namespace {
int calls = 0;
void count_call() { ++calls; }
}

TEST_CASE("[contract][callbacks] moved once closure consumes its target on the first call") {
    co::once_closure empty;
    CHECK_FALSE(empty);
    calls = 0;
    co::once_closure source(&count_call);
    REQUIRE(source);
    co::once_closure target(std::move(source));
    CHECK_FALSE(source);
    REQUIRE(target);
    target();
    CHECK_FALSE(target);
    CHECK(calls == 1);
    target();
    CHECK(calls == 1);

    auto token = std::make_shared<int>(17);
    std::weak_ptr<int> watch = token;
    int seen = 0;
    co::once_closure owner([token, &seen] { seen = *token; });
    token.reset();
    co::once_closure consume(std::move(owner));
    CHECK_FALSE(owner);
    CHECK_FALSE(watch.expired());
    consume();
    CHECK(seen == 17);
    CHECK(watch.expired());
}

TEST_CASE("[contract][callbacks] replacing a closure releases its capture and retains repeat calls") {
    co::closure empty;
    CHECK_FALSE(empty);
    calls = 0;
    co::closure source(&count_call);
    REQUIRE(source);
    co::closure next(std::move(source));
    CHECK_FALSE(source);
    REQUIRE(next);
    auto token = std::make_shared<int>(9);
    std::weak_ptr<int> watch = token;
    co::closure target([token] { calls += *token; });
    token.reset();
    CHECK_FALSE(watch.expired());
    target = std::move(next);
    CHECK(watch.expired());
    CHECK_FALSE(next);
    REQUIRE(target);
    target();
    target();
    CHECK(target);
    CHECK(calls == 2);
}

TEST_CASE("[contract][threads] all memory orders match the standard constants") {
    constexpr co::memorder_t orders[] = {
        co::mo_relaxed, co::mo_consume, co::mo_acquire,
        co::mo_release, co::mo_acq_rel, co::mo_seq_cst
    };
    static_assert(orders[0] == std::memory_order_relaxed);
    static_assert(orders[1] == std::memory_order_consume);
    static_assert(orders[2] == std::memory_order_acquire);
    static_assert(orders[3] == std::memory_order_release);
    static_assert(orders[4] == std::memory_order_acq_rel);
    static_assert(orders[5] == std::memory_order_seq_cst);
    CHECK(std::atomic<int>{7}.load(orders[2]) == 7);
}

TEST_CASE("[contract][threads] fences publish a payload through a relaxed flag") {
    std::atomic<bool> ready{false};
    int payload = 0, observed = 0;
    std::thread reader([&] {
        using Clock = std::chrono::steady_clock;
        const auto limit = Clock::now() + std::chrono::seconds(3);
        while (!ready.load(co::mo_relaxed)) {
            if (Clock::now() >= limit) return;
            std::this_thread::yield();
        }
        co::atomic_thread_fence(co::mo_acquire);
        observed = payload;
    });
    std::thread writer([&] {
        payload = 42;
        co::atomic_thread_fence(co::mo_release);
        ready.store(true, co::mo_relaxed);
    });
    writer.join();
    reader.join();
    CHECK(observed == 42);
}

TEST_CASE("[contract][threads] default sync event releases a native waiter once") {
    co::sync_event gate;
    CHECK_FALSE(gate.wait(10));
    bool completed = false;
    std::thread waiter([&] {
        gate.wait();
        completed = true;
    });
    gate.notify_one();
    waiter.join();
    CHECK(completed);
    CHECK_FALSE(gate.wait(10));
}

TEST_CASE("[contract][tasks] moved scheduler runs pending and newly submitted work") {
    co::sync_event fired;
    std::atomic<int> first{0}, second{0};
    auto jobs = [&] {
        co::tasked source;
        source.run_in([&] { ++first; fired.notify_one(); }, 1);
        return co::tasked(std::move(source));
    }();
    const bool pending = fired.wait(4500);
    jobs.run_in([&] { ++second; fired.notify_one(); }, 0);
    const bool submitted = fired.wait(3000);
    jobs.stop();
    CHECK(pending);
    CHECK(submitted);
    CHECK(first.load() == 1);
    CHECK(second.load() == 1);
}

TEST_CASE("[regression][callbacks] dropping an unused task releases its capture without calling it") {
    int calls = 0;
    std::weak_ptr<int> tracked;
    {
        auto value = std::make_shared<int>(4);
        tracked = value;
        co::once_closure task([value, &calls] { calls += *value; });
        value.reset();
        co::once_closure pending(std::move(task));
        REQUIRE_FALSE(task);
        REQUIRE(pending);
        REQUIRE_FALSE(tracked.expired());
    }
    CHECK(tracked.expired());
    CHECK(calls == 0);
}

TEST_CASE("[regression][callbacks] a throwing task releases its capture and bound argument") {
    auto first = std::make_shared<int>(5);
    auto second = std::make_shared<int>(8);
    std::weak_ptr<int> capture = first, argument = second;
    int calls = 0;
    co::once_closure task([first, &calls](const std::shared_ptr<int>& n) {
        ++calls;
        throw *first + *n;
    }, second);
    first.reset();
    second.reset();
    REQUIRE_FALSE(capture.expired());
    REQUIRE_FALSE(argument.expired());
    int caught = 0;
    try {
        task();
    } catch (int sum) {
        caught = sum;
    }
    CHECK(caught == 13);
    CHECK(capture.expired());
    CHECK(argument.expired());
    REQUIRE_FALSE(task);
    task();
    CHECK(calls == 1);
}
