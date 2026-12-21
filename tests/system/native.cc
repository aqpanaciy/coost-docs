// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/error.h"
#include "co/os.h"
#include "co/time.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <type_traits>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

TEST_CASE("[characterization][system] homedir uses the child profile or an empty path in dd7760f") {
    // Only the isolated test process sees this synthetic profile.
    REQUIRE(SetEnvironmentVariableW(L"USERPROFILE", L"C:\\Test Users\\Reader"));
    CHECK(os::homedir() == "C:/Test Users/Reader");
    REQUIRE(SetEnvironmentVariableW(L"USERPROFILE", nullptr));
    CHECK(os::homedir().empty());
}

TEST_CASE("[contract][system] processor count and page bytes match Windows") {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const int cpus = os::cpunum();
    const auto bytes = os::pagesize();
    CHECK(cpus > 0);
    CHECK(static_cast<DWORD>(cpus) == info.dwNumberOfProcessors);
    CHECK(bytes > 0);
    CHECK(bytes == info.dwPageSize);
}

namespace {
void first_handler(int) {}
void second_handler(int) {}
}

TEST_CASE("[contract][system] typed signal handlers return the previous function by identity") {
    static_assert(std::is_same_v<os::sig_handler_t, void (*)(int)>);
    os::sig_handler_t first = first_handler;
    os::sig_handler_t second = second_handler;
    const auto saved = os::signal(SIGINT, first);
    REQUIRE(saved != SIG_ERR);
    const auto replaced = os::signal(SIGINT, second);
    const auto restored = os::signal(SIGINT, saved);
    CHECK(replaced == first);
    CHECK(restored == second);
    CHECK(os::signal(SIGINT, saved) == saved);
}

TEST_CASE("[characterization][system] string commands report launch even for exit seven in dd7760f") {
    const auto read = [](const char* file) {
        std::ifstream input(file);
        std::string line;
        std::getline(input, line);
        return line;
    };
    const co::string success("echo ready>ready.txt");
    CHECK(os::system(success));
    CHECK(read("ready.txt") == "ready");

    // Establish the interpreter's actual exit status before testing the wrapper.
    const co::string failure("echo reached>failure.txt& exit /b 7");
    REQUIRE(std::system(failure.c_str()) == 7);
    REQUIRE(read("failure.txt") == "reached");
    REQUIRE(DeleteFileW(L"failure.txt"));
    CHECK(os::system(failure));
    CHECK(read("failure.txt") == "reached");
}

TEST_CASE("[contract][system] current error and message are local to each native thread") {
    struct Sample {
        DWORD native = 0;
        int code = 0;
        std::string text;
    } results[2];
    const int codes[] = {ERROR_FILE_NOT_FOUND, ERROR_ACCESS_DENIED};
    std::atomic<int> ready{0};
    static_assert(std::atomic<int>::is_always_lock_free);
    auto worker = [&](int i) {
        const DWORD saved = GetLastError();
        co::error(codes[i]);
        // No OS calls or test framework assertions while the errors are live.
        ready.fetch_add(1);
        while (ready.load() != 2) {}
        results[i].native = GetLastError();
        results[i].code = co::error();
        results[i].text = co::strerror();
        SetLastError(saved);
    };
    std::thread a(worker, 0), b(worker, 1);
    a.join();
    b.join();
    for (int i = 0; i < 2; ++i) {
        CAPTURE(i);
        const std::string expected = co::strerror(codes[i]);
        CHECK(results[i].native == static_cast<DWORD>(codes[i]));
        CHECK(results[i].code == codes[i]);
        CHECK_FALSE(expected.empty());
        CHECK(results[i].text == expected);
    }
    CHECK(results[0].text != results[1].text);
}

namespace {
template<class Unit, class Read>
void check_epoch(Read read) {
    using namespace std::chrono;
    // Windows file time may lag the precise system clock by a clock tick.
    const auto tolerance = duration_cast<Unit>(milliseconds(32)).count();
    const auto start = steady_clock::now();
    const auto before = system_clock::now();
    const auto sample = read();
    const auto after = system_clock::now();
    const auto elapsed = steady_clock::now() - start;
    REQUIRE_MESSAGE(after >= before, "Wall clock moved backwards during sampling");
    REQUIRE_MESSAGE(after - before <= elapsed + milliseconds(32),
                    "Wall clock changed during sampling");
    const auto lower = duration_cast<Unit>(before.time_since_epoch()).count();
    const auto upper = duration_cast<Unit>(after.time_since_epoch()).count();
    CHECK(sample >= lower - tolerance);
    CHECK(sample <= upper + tolerance);
}
}

TEST_CASE("[contract][system] epoch nanoseconds and microseconds match the system clock") {
    check_epoch<std::chrono::nanoseconds>([] { return co::now.ns(); });
    check_epoch<std::chrono::microseconds>([] { return co::now.us(); });
}

TEST_CASE("[contract][system] monotonic milliseconds stay between nanosecond samples and advance") {
    using namespace std::chrono;
    const auto sample = [] {
        // tag::bracket[]
        const auto before = co::mono_time.ns();
        const auto ms = co::mono_time.ms();
        const auto after = co::mono_time.ns();
        CHECK(before / 1000000 <= ms);
        CHECK(ms <= after / 1000000);
        // end::bracket[]
        return ms;
    };
    const auto deadline = steady_clock::now() + seconds(2);
    const auto first = sample();
    auto previous = first;
    do {
        std::this_thread::sleep_for(milliseconds(2));
        const auto current = sample();
        CHECK(current >= previous);
        previous = current;
    } while (previous == first && steady_clock::now() < deadline);
    CHECK(previous > first);
}
