// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/fs.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
namespace io = std::filesystem;

void make_record(const io::path& path) {
    REQUIRE_FALSE(io::exists(path));
    std::ofstream out(path, std::ios::binary);
    REQUIRE(out.is_open());
    out.write("AB\0CD", 5);
    out.close();
    REQUIRE(out.good());
}

void check_closed(const fs::file& file) {
    CHECK_FALSE(static_cast<bool>(file));
    CHECK(!file);
}

void check_open(fs::file& file) {
    REQUIRE(static_cast<bool>(file));
    CHECK_FALSE(!file);
    CHECK(std::string(file.path()) == "record.bin");
    CHECK(file.exists());
    REQUIRE(file.seek(-2, fs::file::seek_end));
    CHECK(file.read(2) == "CD");
    file.close();
    check_closed(file);
    CHECK(std::string(file.path()) == "record.bin");
    CHECK(file.exists());
}

using Names = std::vector<std::string>;

Names native_names(const io::path& folder) {
    Names result;
    for (const auto& entry : io::directory_iterator(folder)) {
        result.push_back(entry.path().filename().u8string());
    }
    std::sort(result.begin(), result.end());
    return result;
}

void check_directory(fs::dir& dir, const std::string& path) {
    CHECK(std::string(dir.path()) == path);
    Names actual;
    for (const auto& name : dir.all()) actual.emplace_back(name.data(), name.size());
    std::sort(actual.begin(), actual.end());
    CHECK(actual == native_names(path));
}

void check_pass(fs::dir& dir, const Names& expected) {
    auto it = dir.begin();
    const auto end = dir.end();
    REQUIRE(it != end);
    const co::string saved = *it;
    const std::string first(saved.data(), saved.size());
    Names actual;
    while (it != end) {
        REQUIRE(actual.size() < expected.size());
        const auto name = *it;
        CHECK(name != ".");
        CHECK(name != "..");
        actual.emplace_back(name.data(), name.size());
        auto& next = ++it;
        CHECK(&next == &it);
    }
    CHECK(it == end);
    dir.close();
    CHECK(saved == first);
    std::sort(actual.begin(), actual.end());
    CHECK(std::adjacent_find(actual.begin(), actual.end()) == actual.end());
    CHECK(actual == expected);
}
}

TEST_CASE("[characterization][files] file state and stored paths after close in dd7760f") {
    make_record("record.bin");
    fs::file plain;
    fs::file reserved(64);
    for (auto* file : {&plain, &reserved}) {
        check_closed(*file);
        CHECK(std::string(file->path()).empty());
        CHECK_FALSE(file->open("missing.bin", 'r'));
        check_closed(*file);
        CHECK(std::string(file->path()) == "missing.bin");
        CHECK_FALSE(file->exists());
        REQUIRE(file->open("record.bin", 'r'));
        check_open(*file);
    }
    fs::file owned(co::string("record.bin"), 'r');
    fs::file standard(std::string("record.bin"), 'r');
    check_open(owned);
    check_open(standard);
    REQUIRE(io::remove("record.bin"));
    CHECK_FALSE(plain.exists());
    CHECK_FALSE(reserved.exists());
}

TEST_CASE("[contract][files] file move transfers the cursor and releases the handle at scope exit") {
    make_record("cursor.bin");
    {
        std::optional<fs::file> owner;
        {
            fs::file source("cursor.bin", 'r');
            REQUIRE(static_cast<bool>(source));
            REQUIRE(source.read(2) == "AB");
            owner.emplace(std::move(source));
            check_closed(source);
        }
        REQUIRE(static_cast<bool>(*owner));
        CHECK(std::string(owner->path()) == "cursor.bin");
        CHECK(owner->read(3) == std::string("\0CD", 3));
    }
#ifdef _WIN32
    // Zero sharing denies access if the previous reader still owns a handle.
    HANDLE handle = CreateFileW(L"cursor.bin", GENERIC_READ, 0, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(handle != INVALID_HANDLE_VALUE);
    REQUIRE(CloseHandle(handle) != 0);
#else
    // Unlinking an open file succeeds on Linux. Inspect live descriptors instead.
    bool held = false;
    for (const auto& entry : io::directory_iterator("/proc/self/fd")) {
        std::error_code ec;
        if (io::equivalent(entry.path(), "cursor.bin", ec)) held = true;
        if (ec) FAIL("Cannot inspect an open file descriptor");
    }
    REQUIRE_FALSE(held);
    REQUIRE(io::is_regular_file("cursor.bin"));
#endif
    REQUIRE(io::remove("cursor.bin"));
}

TEST_CASE("[contract][files] directory constructors and open recover from invalid paths") {
    const std::string name("catalog");
    REQUIRE(io::create_directory(name));
    make_record("catalog/one.bin");
    {
        fs::dir raw(name.c_str());
        fs::dir owned{co::string(name)};
        fs::dir standard(name);
        check_directory(raw, name);
        check_directory(owned, name);
        check_directory(standard, name);
        fs::dir dir;
        CHECK_FALSE(dir.open(""));
        REQUIRE(dir.open(name.c_str()));
        check_directory(dir, name);
        CHECK_FALSE(dir.open(co::string("absent")));
        REQUIRE(dir.open(co::string(name)));
        check_directory(dir, name);
        CHECK_FALSE(dir.open(std::string()));
        REQUIRE(dir.open(name));
        check_directory(dir, name);
    }
    REQUIRE(io::remove("catalog/one.bin"));
    REQUIRE(io::remove(name));
}

TEST_CASE("[contract][files] moving a directory leaves the source reusable and the owner independent") {
    REQUIRE(io::create_directory("left"));
    REQUIRE(io::create_directory("right"));
    make_record("left/first.bin");
    make_record("right/second.bin");
    {
        std::optional<fs::dir> owner;
        {
            fs::dir source;
            REQUIRE(source.open("left"));
            owner.emplace(std::move(source));
            REQUIRE(source.open("right"));
            check_directory(source, "right");
        }
        check_directory(*owner, "left");
    }
    REQUIRE(io::remove("left/first.bin"));
    REQUIRE(io::remove("right/second.bin"));
    REQUIRE(io::remove("left"));
    REQUIRE(io::remove("right"));
}

TEST_CASE("[contract][files] directory iteration matches native names on two independent passes") {
    REQUIRE(io::create_directory("tree"));
    fs::dir dir;
    REQUIRE(dir.open("tree"));
    CHECK(dir.begin() == dir.end());
    dir.close();

    REQUIRE(io::create_directory("tree/nested"));
    make_record("tree/z.bin");
    make_record("tree/a.bin");
    make_record("tree/nested/hidden.bin");
    const auto expected = native_names("tree");
    REQUIRE(expected.size() == 3);
    for (int pass = 0; pass < 2; ++pass) {
        CAPTURE(pass);
        REQUIRE(dir.open("tree"));
        check_pass(dir, expected);
    }
    REQUIRE(io::remove("tree/nested/hidden.bin"));
    REQUIRE(io::remove("tree/nested"));
    REQUIRE(io::remove("tree/a.bin"));
    REQUIRE(io::remove("tree/z.bin"));
    REQUIRE(io::remove("tree"));
}
