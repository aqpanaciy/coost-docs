// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/fs.h"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
namespace io = std::filesystem;

void make_file(const io::path& path, const std::string& bytes) {
    REQUIRE_FALSE(io::exists(path));
    std::ofstream out(path, std::ios::binary);
    REQUIRE(out.is_open());
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    REQUIRE(out.good());
}

void check_bytes(const io::path& path, const std::string& bytes) {
    REQUIRE(io::is_regular_file(path));
    REQUIRE(io::file_size(path) == bytes.size());
    std::ifstream in(path, std::ios::binary);
    std::string actual(bytes.size(), '\0');
    REQUIRE(in.read(actual.data(), static_cast<std::streamsize>(actual.size())).good());
    CHECK(actual == bytes);
}

void check_kind(const io::path& path) {
    const std::string name = path.u8string();
    CAPTURE(name);
    const co::string owned(name);
    const bool present = io::exists(path);
    const bool directory = io::is_directory(path);
    CHECK(fs::exists(name.c_str()) == present);
    CHECK(fs::exists(name) == present);
    CHECK(fs::exists(owned) == present);
    CHECK(fs::isdir(name.c_str()) == directory);
    CHECK(fs::isdir(name) == directory);
    CHECK(fs::isdir(owned) == directory);
}

void check_metadata(const io::path& path, std::int64_t size, std::int64_t ticks) {
    const std::string name = path.u8string();
    CAPTURE(name);
    const co::string owned(name);
    CHECK(fs::fsize(name) == size);
    CHECK(fs::fsize(owned) == size);
    CHECK(fs::mtime(name) == ticks);
    CHECK(fs::mtime(owned) == ticks);
}

template<class Path>
void check_tree(const Path& name, const io::path& root) {
    const auto parent = root / "middle";
    const auto leaf = parent / "leaf";
    REQUIRE_FALSE(io::exists(root));
    CHECK_FALSE(fs::mkdir(name, false));
    CHECK_FALSE(io::exists(root));
    REQUIRE(fs::mkdir(name, true));
    CHECK(io::is_directory(root));
    CHECK(io::is_directory(parent));
    CHECK(io::is_directory(leaf));
    REQUIRE(io::remove(leaf));
    REQUIRE(io::remove(parent));
    REQUIRE(io::remove(root));
}
}

TEST_CASE("[contract][files] UTF-8 paths distinguish absent entries from files and directories") {
    const auto folder = io::u8path(u8"\u0430\u0440\u0445\u0438\u0432");
    const auto file = folder / io::u8path(u8"\u6570\u636e.bin");
    REQUIRE(io::create_directory(folder));
    check_kind(folder);
    check_kind(file);
    make_file(file, "data");
    check_kind(file);
    REQUIRE(io::remove(file));
    check_kind(file);
    REQUIRE(io::remove(folder));
}

#ifdef _WIN32
TEST_CASE("[characterization][files] sizes and modification ticks match Windows in dd7760f") {
#else
TEST_CASE("[characterization][files] sizes and modification seconds match stat in da8f57a") {
#endif
    const auto file = io::u8path(u8"\u0434\u0430\u043d\u043d\u044b\u0435.bin");
    REQUIRE_FALSE(io::exists(file));
    check_metadata(file, -1, -1);
    for (const auto& bytes : {std::string(), std::string("A\0B\xff", 4)}) {
        make_file(file, bytes);
        // Keep modification time distinct from creation time. Read back the
        // actual stored ticks instead of assuming a filesystem resolution.
#ifdef _WIN32
        HANDLE h = CreateFileW(file.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        REQUIRE(h != INVALID_HANDLE_VALUE);
        const FILETIME stamp = {0x12345678, 0x01d90000};
        const BOOL set = SetFileTime(h, nullptr, nullptr, &stamp);
        REQUIRE(CloseHandle(h) != 0);
        REQUIRE(set != 0);
        WIN32_FILE_ATTRIBUTE_DATA data{};
        REQUIRE(GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data) != 0);
        const auto size = (std::int64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
        const auto& time = data.ftLastWriteTime;
        const auto ticks = (std::int64_t(time.dwHighDateTime) << 32) | time.dwLowDateTime;
#else
        const timespec stamp[] = {{0, UTIME_OMIT}, {1670000000, 123456789}};
        REQUIRE(::utimensat(AT_FDCWD, file.c_str(), stamp, 0) == 0);
        struct stat data{};
        REQUIRE(::stat(file.c_str(), &data) == 0);
        const auto size = data.st_size;
        const auto ticks = data.st_mtime;
#endif
        REQUIRE(size == static_cast<std::int64_t>(bytes.size()));
        check_metadata(file, size, ticks);
        REQUIRE(io::remove(file));
    }
}

TEST_CASE("[contract][files] owned paths create missing parents only with recursion") {
    check_tree(co::string("owned/middle/leaf"), "owned");
    check_tree(std::string("standard/middle/leaf"), "standard");
}

TEST_CASE("[characterization][files] recursive mkdir restores the mutable path in dd7760f") {
    char path[] = "nested/middle/leaf";
    const char expected[] = "nested/middle/leaf";
    REQUIRE_FALSE(io::exists("nested"));
    CHECK_FALSE(fs::mkdir(path, false));
    CHECK(std::memcmp(path, expected, sizeof path) == 0);
    CHECK_FALSE(io::exists("nested"));
    REQUIRE(fs::mkdir(path, true));
    CHECK(std::memcmp(path, expected, sizeof path) == 0);
    REQUIRE(io::is_directory(expected));
    REQUIRE(io::remove(expected));
    REQUIRE(io::remove("nested/middle"));
    REQUIRE(io::remove("nested"));

    make_file("nested", "blocker");
    CHECK_FALSE(fs::mkdir(path, true));
    CHECK(std::memcmp(path, expected, sizeof path) == 0);
    check_bytes("nested", "blocker");
    REQUIRE(io::remove("nested"));
}

TEST_CASE("[contract][files] moving binary data preserves the source on a missing parent") {
    const co::string from("input.bin"), to("output.bin"), bad("missing/other.bin");
    const std::string bytes("A\0B\xff", 4);
    make_file("input.bin", bytes);
    REQUIRE_FALSE(io::exists("missing"));
    REQUIRE_FALSE(io::exists("output.bin"));
    CHECK_FALSE(fs::mv(from, bad));
    CHECK_FALSE(io::exists("missing"));
    check_bytes("input.bin", bytes);
    REQUIRE(fs::mv(from, to));
    CHECK_FALSE(io::exists("input.bin"));
    check_bytes("output.bin", bytes);
    REQUIRE(io::remove("output.bin"));
}
