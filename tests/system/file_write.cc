// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/fs.h"
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("[contract][files] write distinguishes terminated text from strings and a zero byte") {
    const char* path = "write-bytes.bin";
    REQUIRE_FALSE(std::filesystem::exists(path));
    fs::file out;
    REQUIRE(out.open(path, 'w'));
    const char* data = "A\0B";
    CHECK(out.write(data) == 1);
    CHECK(out.write(co::string(data, 3)) == 3);
    CHECK(out.write(std::string(data, 3)) == 3);
    CHECK(out.write('\0') == 1);
    out.close();

    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.is_open());
    const char expected[] = {'A', 'A', 0, 'B', 'A', 0, 'B', 0};
    char actual[sizeof expected] = {};
    REQUIRE(in.read(actual, sizeof actual).good());
    for (size_t i = 0; i < sizeof expected; ++i) {
        CAPTURE(i);
        CHECK(actual[i] == expected[i]);
    }
    CHECK(in.peek() == std::char_traits<char>::eof());
    CHECK_FALSE(in.bad());
    in.close();
    CHECK(std::filesystem::remove(path));
}

TEST_CASE("[contract][files] empty text and empty strings write no bytes") {
    const char* path = "write-empty.bin";
    REQUIRE_FALSE(std::filesystem::exists(path));
    fs::file out;
    REQUIRE(out.open(path, 'w'));
    CHECK(out.write("") == 0);
    CHECK(out.write(co::string()) == 0);
    CHECK(out.write(std::string()) == 0);
    out.close();

    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.is_open());
    CHECK(in.peek() == std::char_traits<char>::eof());
    CHECK_FALSE(in.bad());
    in.close();
    CHECK(std::filesystem::remove(path));
}
