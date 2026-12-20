// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/atomic.h"
#include "co/thread.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <vector>

TEST_CASE("[contract][threads] concurrent fetch add hands out distinct tickets") {
    constexpr int workers = 8, rounds = 512;
    std::array<int, workers * rounds> tickets{};
    int next = 0;
    co::sync_event start(true, false), ready;
    std::atomic<int> arrived{0};
    std::vector<std::thread> threads;
    for (int i = 0; i < workers; ++i) {
        threads.emplace_back([&, i] {
            if (++arrived == workers) ready.notify_one();
            if (!start.wait(5000)) return;
            for (int j = 0; j < rounds; ++j)
                tickets[i * rounds + j] = co::atomic_fetch_add(&next, 1, co::mo_relaxed);
        });
    }
    const bool all = ready.wait(3000);
    start.notify_all();
    for (auto& t : threads) t.join();
    REQUIRE(all);
    CHECK(co::atomic_load(&next) == workers * rounds);
    std::sort(tickets.begin(), tickets.end());
    CHECK(tickets.front() == 0);
    CHECK(tickets.back() == workers * rounds - 1);
    CHECK(std::adjacent_find(tickets.begin(), tickets.end()) == tickets.end());
}

TEST_CASE("[contract][threads] atomic operations distinguish old and new values") {
    unsigned v = 0;
    co::atomic_store(&v, 7u, co::mo_release);
    CHECK(co::atomic_load(&v, co::mo_acquire) == 7u);
    CHECK(co::atomic_swap(&v, 2u) == 7u);
    CHECK(co::atomic_compare_swap(&v, 3u, 5u) == 2u);
    CHECK(co::atomic_bool_cas(&v, 2u, 8u));
    CHECK(co::atomic_fetch_sub(&v, 3u) == 8u);
    CHECK(co::atomic_sub(&v, 2u) == 3u);
    CHECK(co::atomic_add(&v, 4u) == 7u);
    CHECK(co::atomic_fetch_inc(&v) == 7u);
    CHECK(co::atomic_fetch_dec(&v) == 8u);
    CHECK(co::atomic_dec(&v) == 6u);
    CHECK(co::atomic_fetch_and(&v, 3u) == 6u);
    CHECK(co::atomic_fetch_or(&v, 8u) == 2u);
    CHECK(co::atomic_fetch_xor(&v, 9u) == 10u);
    CHECK(co::atomic_and(&v, 1u) == 1u);
    CHECK(co::atomic_or(&v, 4u) == 5u);
    CHECK(co::atomic_xor(&v, 7u) == 2u);
    CHECK(co::atomic_load(&v) == 2u);
}
