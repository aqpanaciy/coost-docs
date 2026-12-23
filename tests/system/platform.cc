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
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>
#endif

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

#ifdef _WIN32
TEST_CASE("[characterization][files] missing file preserves the Windows error code") {
#else
TEST_CASE("[characterization][files] missing file preserves ENOENT") {
#endif
    fs::file file;
    const bool opened = file.open("missing.bin", 'r');
    const int code = co::error();
    CHECK_FALSE(opened);
#ifdef _WIN32
    CHECK(code == ERROR_FILE_NOT_FOUND);
#else
    CHECK(code == ENOENT);
#endif
    CHECK(*co::strerror(code) != '\0');
    CHECK(fs::fsize("missing.bin") == -1);
    CHECK(fs::mtime("missing.bin") == -1);
}

namespace {
void check_link(const wchar_t* path) {
#ifdef _WIN32
    // MinGW can report false from is_symlink. Query the entry itself on Windows.
    WIN32_FIND_DATAW entry{};
    const HANDLE search = FindFirstFileW(path, &entry);
    REQUIRE(search != INVALID_HANDLE_VALUE);
    CHECK(FindClose(search) != 0);
    REQUIRE((entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0);
    CHECK(entry.dwReserved0 == IO_REPARSE_TAG_SYMLINK);
#else
    const auto link = std::filesystem::path(path);
    REQUIRE(std::filesystem::is_symlink(link));
    CHECK(std::filesystem::read_symlink(link) == "source");
#endif
    std::string contents;
    std::ifstream(std::filesystem::path(path)) >> contents;
    CHECK(contents == "target");
}

void check_removed(const char* path) {
    CHECK(std::filesystem::symlink_status(path).type() == std::filesystem::file_type::not_found);
    std::string contents;
    std::ifstream("source") >> contents;
    CHECK(contents == "target");
}
}

TEST_CASE("[contract][files] symbolic link points to a separate file") {
    std::ofstream("source") << "target";
    REQUIRE(fs::exists("source"));
    defer(fs::rm("source"));
    const bool linked = fs::symlink("source", "link");
    const int code = co::error();
#ifdef _WIN32
    if (!linked && code == ERROR_PRIVILEGE_NOT_HELD) {
        std::puts("SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)");
        return;
    }
#endif
    CAPTURE(code);
    REQUIRE(linked);
    check_link(L"link");
    CHECK(fs::file("link", 'r').read(6) == "target");
    REQUIRE(fs::rm("link"));
    CHECK(fs::exists("source"));
    check_removed("link");
    REQUIRE(fs::symlink(std::string("source"), std::string("second")));
    check_link(L"second");
    REQUIRE(fs::rm(std::string("second")));
    check_removed("second");
    REQUIRE(fs::symlink(co::string("source"), co::string("third")));
    check_link(L"third");
    REQUIRE(fs::rm(co::string("third")));
    check_removed("third");
    CHECK(std::filesystem::file_size("source") == 6);
}

#ifdef _WIN32
TEST_CASE("[contract][system] process identity and paths agree with Windows") {
#else
TEST_CASE("[contract][system] process identity and paths agree with Linux") {
#endif
    namespace io = std::filesystem;
#ifdef _WIN32
    CHECK(os::pid() == static_cast<int>(GetCurrentProcessId()));
#else
    CHECK(os::pid() == ::getpid());
#endif
    CHECK(io::equivalent(io::current_path(), io::u8path(os::cwd().c_str())));
    const auto exe = io::u8path(os::exepath().c_str());
    CHECK(io::is_regular_file(exe));
#ifdef _WIN32
    CHECK(exe.filename() == "api_tests.exe");
#else
    CHECK(exe.filename() == "api_tests");
#endif
    CHECK(exe.filename() == io::u8path(os::exename().c_str()));
    CHECK(io::equivalent(exe.parent_path(), io::u8path(os::exedir().c_str())));
}

#ifdef __linux__
TEST_CASE("[contract][files] mode bits deny and restore file reads") {
    std::ofstream("private") << "ok";
    REQUIRE(::chmod("private", 0000) == 0);
    defer(::chmod("private", 0600));
    fs::file file;
    const bool opened = file.open("private", 'r');
    const int code = co::error();
    CHECK_FALSE(opened);
    CHECK(code == EACCES);
    REQUIRE(::chmod("private", 0600) == 0);
    REQUIRE(file.open("private", 'r'));
    CHECK(file.read(2) == "ok");
}
#endif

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

TEST_CASE("[characterization][files] missing parent prevents creation and rename") {
    std::ofstream("original.bin") << "intact";
    fs::file file;
    const bool created = file.open("absent/new.bin", 'w');
    const int code = co::error();
    CHECK_FALSE(created);
#ifdef _WIN32
    CHECK(code == ERROR_PATH_NOT_FOUND);
#else
    CHECK(code == ENOENT);
#endif
    CHECK_FALSE(fs::mv("original.bin", "absent/new.bin"));
    CHECK_FALSE(std::filesystem::exists("absent"));
    std::string contents;
    std::ifstream("original.bin") >> contents;
    CHECK(contents == "intact");
}

TEST_CASE("[contract][files] directory and seek agree with native file contents") {
    const std::string folder("records");
    REQUIRE(std::filesystem::create_directory(folder));
    const std::string name = folder + "/values";
    std::ofstream(name, std::ios::binary).write("abcde", 5);
    fs::dir dir;
    REQUIRE(dir.open(folder));
    const auto names = dir.all();
    REQUIRE(names.size() == 1);
    CHECK(names.front() == "values");
    dir.close();
    fs::file file;
    REQUIRE(file.open(name, 'r'));
    CHECK(file.size() == 5);
    REQUIRE(file.seek(1, fs::file::seek_beg));
    CHECK(file.read(2) == "bc");
    REQUIRE(file.seek(-1, fs::file::seek_cur));
    CHECK(file.read(1) == "c");
    REQUIRE(file.seek(-1, fs::file::seek_end));
    CHECK(file.read(8) == "e");
    CHECK(file.read(1).empty());
    file.close();
    const auto moved = folder + "/moved";
    REQUIRE(fs::mv(name, moved));
    CHECK(std::filesystem::file_size(moved) == 5);
    REQUIRE(fs::rm(moved));
    CHECK_FALSE(std::filesystem::exists(moved));
    CHECK(fs::rm(co::string(folder)));
}

TEST_CASE("[contract][files] bounded read leaves guard bytes untouched at EOF") {
    std::ofstream("sample", std::ios::binary).write("abc", 3);
    fs::file input;
    REQUIRE(input.open(co::string("sample"), 'r'));
    char buffer[] = "......";
    REQUIRE(input.read(buffer + 1, 4) == 3);
    CHECK(std::string(buffer, 6) == ".abc..");
    CHECK(input.read(buffer, 1) == 0);
    CHECK(std::string(buffer, 6) == ".abc..");
}
