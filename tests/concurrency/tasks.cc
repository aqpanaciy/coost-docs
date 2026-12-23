// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/tasked.h"
#include "co/thread.h"
#include "co/time.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <memory>
#include <type_traits>

TEST_CASE("[contract][tasks] immediate work completes and stop releases pending captures") {
    co::sync_event fired;
    std::atomic<int> calls{0};
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> pending = token;
    co::tasked jobs;
    jobs.run_in([token, &calls] { ++calls; }, 3600);
    token.reset();
    CHECK_FALSE(pending.expired());
    jobs.run_in([&] {
        ++calls;
        fired.notify_one();
    }, 0);
    std::fputs("delay=0 pending=3600 phase=waiting\n", stderr);
    std::fflush(stderr);
    const bool ready = fired.wait(3000);
    std::fputs("phase=stop\n", stderr);
    std::fflush(stderr);
    jobs.stop();
    CHECK(ready);
    CHECK(calls.load() == 1);
    CHECK(pending.expired());
}

TEST_CASE("[contract][slow] periodic work repeats until stopped") {
    co::sync_event twice;
    std::atomic<int> ticks{0};
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> pending = token;
    co::tasked jobs;
    // tag::periodic[]
    jobs.run_every([&, token] {
        if (++ticks == 2) twice.notify_one();
    }, 1);
    // end::periodic[]
    token.reset();
    std::fputs("period=1 phase=waiting-for-two\n", stderr);
    std::fflush(stderr);
    const bool ready = twice.wait(7000);
    std::fputs("phase=stop\n", stderr);
    std::fflush(stderr);
    jobs.stop();
    CHECK(ready);
    CHECK(ticks.load() >= 2);
    CHECK(pending.expired());
}

TEST_CASE("[contract][slow] calendar work reaches the requested local second") {
    co::sync_event fired;
    std::atomic<int> calls{0};
    co::tasked jobs;
    const auto target = std::time(nullptr) + 4;
    const auto local = *std::localtime(&target);
    std::atomic<std::time_t> actual{0};
    std::fprintf(stderr, "target=%02d:%02d:%02d phase=register\n",
                 local.tm_hour, local.tm_min, local.tm_sec);
    std::fflush(stderr);
    // tag::calendar[]
    jobs.run_at([&] {
        actual = std::time(nullptr);
        ++calls;
        fired.notify_one();
    }, local.tm_hour, local.tm_min, local.tm_sec);
    // end::calendar[]
    const bool ready = fired.wait(9000);
    std::fputs("phase=stop\n", stderr);
    std::fflush(stderr);
    jobs.stop();
    REQUIRE(ready);
    CHECK(calls.load() == 1);
    CHECK(actual.load() >= target - 1);
    CHECK(actual.load() <= target + 4);
}

TEST_CASE("[contract][slow] delayed work fires once before the pending task") {
    co::sync_event fired;
    std::atomic<int> early{0}, late{0};
    co::tasked jobs;
    jobs.run_in([&] { ++late; }, 3600);
    jobs.run_in([&] { ++early; fired.notify_one(); }, 2);
    const bool immediate = fired.wait(50);
    const bool arrived = immediate || fired.wait(6000);
    jobs.stop();
    CHECK_FALSE(immediate);
    CHECK(arrived);
    CHECK(early.load() == 1);
    CHECK(late.load() == 0);
}

TEST_CASE("[contract][tasks] monotonic readings bracket elapsed timer units") {
    co::timer clock;
    const auto begin = co::mono_time.us();
    clock.restart();
    time::sleep(10);
    const auto elapsed = clock.us();
    const auto millis = clock.ms();
    const auto end = co::mono_time.us();
    CHECK(elapsed > 0);
    CHECK(end - begin >= elapsed);
    CHECK(millis >= elapsed / 1000);
    CHECK(millis <= (end - begin) / 1000 + 1);
}

TEST_CASE("[contract][slow] daily task reaches its first local deadline and releases its capture") {
    using Daily = void (co::tasked::*)(co::closure&&, int, int, int);
    static_assert(std::is_same_v<decltype(&co::tasked::run_daily), Daily>);
    // tag::first_daily[]
    co::sync_event fired;
    std::atomic<int> calls{0};
    std::atomic<std::time_t> actual{0};
    auto token = std::make_shared<int>(1);
    const std::weak_ptr<int> pending = token;
    co::tasked jobs;
    const auto target = std::time(nullptr) + 4;
    const auto local = *std::localtime(&target);
    jobs.run_daily([&, token] {
        actual = std::time(nullptr);
        calls += *token;
        fired.notify_one();
    }, local.tm_hour, local.tm_min, local.tm_sec);
    token.reset();
    const bool ready = fired.wait(9000);
    const bool retained = !pending.expired();
    jobs.stop();
    // end::first_daily[]
    CHECK(retained);
    REQUIRE(ready);
    CHECK(calls.load() == 1);
    CHECK(actual.load() >= target - 1);
    CHECK(actual.load() <= target + 4);
    CHECK(pending.expired());
}
