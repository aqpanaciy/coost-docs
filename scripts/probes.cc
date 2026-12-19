// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif

TEST_CASE("[probe] fail") { CHECK(2 + 2 == 5); }
TEST_CASE("[probe] xfail") { CHECK(2 + 2 == 5); }
TEST_CASE("[probe] xpass") { CHECK(2 + 2 == 4); }
TEST_CASE("[probe] skip" * doctest::skip()) { FAIL("must not execute"); }

TEST_CASE("[probe] crash") {
#ifdef _WIN32
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
#endif
    std::fputs("probe: abort\n", stderr);
    std::fflush(stderr);
    std::abort();
}

TEST_CASE("[probe] timeout") {
    std::fputs("schedulers=4 phase=waiting\n", stderr);
    std::fflush(stderr);
    std::this_thread::sleep_for(std::chrono::seconds(30));
}

TEST_CASE("[probe] isolation") {
    auto temp = std::filesystem::temp_directory_path();
    if (!temp.has_filename()) temp = temp.parent_path();
    CHECK(std::filesystem::current_path().lexically_normal() == temp.lexically_normal());
    std::signal(SIGTERM, SIG_IGN);
#ifdef _WIN32
    _putenv_s("COOST_PROBE", "child");
#else
    setenv("COOST_PROBE", "child", 1);
#endif
}
