// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/atomic.h"
#include "co/closure.h"
#include "co/thread.h"
#include <memory>
#include <cstdio>
#include <vector>

TEST_CASE("[contract][callbacks] bound values and captures live until the last call") {
    int total = 0;
    std::weak_ptr<int> first, second;
    {
        auto a = std::make_shared<int>(2);
        auto b = std::make_shared<int>(5);
        first = a;
        second = b;
        int n = 3;
        co::once_closure once([a, &total](int v) { total += *a * v; }, n);
        co::closure repeat([b, &total](int v) { total += *b * v; }, n);
        a.reset();
        b.reset();
        n = 9;
        CHECK_FALSE(first.expired());
        once();
        CHECK(total == 6);
        CHECK(first.expired());
        CHECK(!once);
        repeat();
        repeat();
        CHECK(total == 36);
        CHECK_FALSE(second.expired());
    }
    CHECK(second.expired());
}

TEST_CASE("[contract][threads] start gate protects a complete atomic count") {
    constexpr int workers = 4;
    int count = 0, arrived = 0;
    co::sync_event all_ready, start(true, false);
    std::vector<std::thread> threads;
    for (int i = 0; i < workers; ++i) {
        threads.emplace_back([&] {
            co::atomic_inc(&arrived);
            if (co::atomic_load(&arrived) == workers) all_ready.notify_one();
            if (start.wait(4000)) {
                for (int j = 0; j < 1000; ++j) co::atomic_inc(&count);
            }
        });
    }
    std::fputs("workers=4 iterations=1000 phase=barrier\n", stderr);
    std::fflush(stderr);
    const bool ready = all_ready.wait(2000);
    const int before = co::atomic_load(&count);
    start.notify_all();
    std::fputs("phase=join\n", stderr);
    std::fflush(stderr);
    for (auto& thread : threads) thread.join();
    CHECK(ready);
    CHECK(before == 0);
    CHECK(co::atomic_load(&count) == workers * 1000);
    CHECK(start.wait(10));
    start.reset();
    CHECK_FALSE(start.wait(10));
}

TEST_CASE("[contract][threads] one signal is consumed by one wait") {
    co::sync_event event;
    event.notify_one();
    CHECK(event.wait(50));
    CHECK_FALSE(event.wait(10));
}

TEST_CASE("[contract][threads] compare and swap returns the previous value") {
    int state = 17;
    CHECK(co::atomic_cas(&state, 17, 18) == 17);
    CHECK(co::atomic_load(&state) == 18);
    CHECK(co::atomic_cas(&state, 17, 20) == 18);
    CHECK(co::atomic_load(&state) == 18);
}

TEST_CASE("[contract][threads] a moved event retains its initial signal") {
    co::sync_event original(false, true);
    co::sync_event moved(std::move(original));
    CHECK(moved.wait(200));
    CHECK_FALSE(moved.wait(15));
    const auto id = co::thread_id();
    CHECK(id == co::thread_id());
    uint32 other = id;
    std::thread worker([&] { other = co::thread_id(); });
    worker.join();
    CHECK(other != id);
}
