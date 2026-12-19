// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/defer.h"
#include "co/error.h"
#include "co/fs.h"
#include "co/os.h"
#include "co/path.h"
#include "co/time.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

TEST_CASE("[contract][files] normalized components preserve the root") {
    CHECK(path::clean("") == ".");
    CHECK(path::clean("/a//./b/../../..") == "/");
    CHECK(path::clean("a/../../c") == "../c");
    CHECK(path::join("a", "", "./b", "../file") == "a/file");
}

TEST_CASE("[contract][files] binary file survives rename and cleanup") {
    REQUIRE(fs::mkdir("store"));
    fs::file file;
    REQUIRE(file.open("store/in", 'w'));
    const char data[] = {'A', 0, char(255), 'B'};
    REQUIRE(file.write(data, sizeof data) == sizeof data);
    file.close();
    REQUIRE(fs::mv("store/in", "store/out"));
    CHECK_FALSE(fs::exists("store/in"));
    CHECK(fs::fsize("store/out") == 4);
    CHECK(fs::mtime("store/out") > 0);
    REQUIRE(file.open("store/out", 'r'));
    CHECK(file.read(10) == co::string(data, sizeof data));
    CHECK(file.read(1).empty());
    file.close();
    REQUIRE(fs::rm("store/out"));
    REQUIRE(fs::rm("store"));
    CHECK_FALSE(fs::exists("store"));
}

TEST_CASE("[characterization][files] missing file preserves the Windows error code") {
    fs::file file;
    const bool opened = file.open("missing.bin", 'r');
    const int code = co::error();
    CHECK_FALSE(opened);
    CHECK(code == ERROR_FILE_NOT_FOUND);
    CHECK(*co::strerror(code) != '\0');
    CHECK(fs::fsize("missing.bin") == -1);
    CHECK(fs::mtime("missing.bin") == -1);
}

TEST_CASE("[contract][files] symbolic link points to a separate file") {
    std::ofstream("source") << "target";
    REQUIRE(fs::exists("source"));
    defer(fs::rm("source"));
    const bool linked = fs::symlink("source", "link");
    const int code = co::error();
    if (!linked && code == ERROR_PRIVILEGE_NOT_HELD) {
        std::puts("SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)");
        return;
    }
    CAPTURE(code);
    REQUIRE(linked);
    // Inspect the link itself and distinguish symlinks from other reparse points.
    WIN32_FIND_DATAW entry{};
    const HANDLE search = FindFirstFileW(L"link", &entry);
    REQUIRE(search != INVALID_HANDLE_VALUE);
    CHECK(FindClose(search) != 0);
    REQUIRE((entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0);
    CHECK(entry.dwReserved0 == IO_REPARSE_TAG_SYMLINK);
    CHECK(fs::file("link", 'r').read(6) == "target");
    REQUIRE(fs::rm("link"));
    CHECK(fs::exists("source"));
}

TEST_CASE("[contract][system] process identity and paths agree with Windows") {
    namespace io = std::filesystem;
    CHECK(os::pid() == static_cast<int>(GetCurrentProcessId()));
    CHECK(io::equivalent(io::current_path(), io::u8path(os::cwd().c_str())));
    const auto exe = io::u8path(os::exepath().c_str());
    CHECK(io::is_regular_file(exe));
    CHECK(exe.filename() == "api_tests.exe");
    CHECK(exe.filename() == io::u8path(os::exename().c_str()));
    CHECK(io::equivalent(exe.parent_path(), io::u8path(os::exedir().c_str())));
}

TEST_CASE("[contract][system] environment changes are reversible") {
    const char* key = "COOST_DOCS_STAGE5_CHILD";
    REQUIRE(os::env(key).empty());
    REQUIRE(os::env(key, "local"));
    CHECK(os::env(key) == "local");
    REQUIRE(os::env(key, nullptr));
    CHECK(os::env(key).empty());
}

TEST_CASE("[contract][system] local command leaves a marker") {
    REQUIRE(os::system("echo done>command.txt"));
    std::string line;
    std::getline(std::ifstream("command.txt"), line);
    CHECK(line == "done");
}

namespace {
volatile std::sig_atomic_t observed = 0;
void receive(int id) { observed = id; }
}

TEST_CASE("[contract][system] signal handler is restored") {
    // tag::signal[]
    const auto old = os::signal(SIGINT, receive);
    REQUIRE(old != SIG_ERR);
    const int result = std::raise(SIGINT);
    const auto replaced = os::signal(SIGINT, old);
    // end::signal[]
    CHECK(replaced != SIG_ERR);
    CHECK(result == 0);
    CHECK(int(observed) == SIGINT);
    CHECK(os::signal(SIGINT, old) == old);
}

TEST_CASE("[contract][system] calendar and elapsed time use distinct clocks") {
    using namespace std::chrono;
    const auto unix_ms = [] {
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    };
    const auto before = unix_ms();
    const auto calendar = co::now.ms();
    const auto after = unix_ms();
    CHECK(calendar >= before - 1000);
    CHECK(calendar <= after + 1000);
    CHECK(co::now.str("%Y-%m-%d").size() == 10);
    const auto start = co::mono_time.ns();
    co::timer timer;
    std::this_thread::sleep_for(milliseconds(2));
    const auto elapsed = timer.ns();
    const auto end = co::mono_time.ns();
    CHECK(end >= start);
    CHECK(elapsed > 0);
    CHECK(elapsed <= end - start);
}
