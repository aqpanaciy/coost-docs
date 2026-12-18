// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <cstring>
#include <string>
#include <utility>

TEST_CASE("[characterization][strings] empty and reserved storage in 9f4986a") {
    co::string s;
    CHECK(s.empty());
    CHECK(s.size() == 0);
    CHECK(s.data() == nullptr);
    CHECK(std::strcmp(s.c_str(), "") == 0);
    co::string reserved(16);
    CHECK(reserved.empty());
    CHECK(reserved.capacity() >= 16);
    co::string repeated(3, 'x');
    CHECK(repeated == "xxx");
}

TEST_CASE("[contract][strings] growing storage preserves the initialized prefix") {
    co::string s("A\0B", 3);
    std::string expected("A\0B", 3);
    const auto old = s.capacity();
    s.reserve(old + 64);
    REQUIRE(s.capacity() >= old + 64);
    CHECK(s == expected);
    s.resize(6);
    REQUIRE(s.size() == 6);
    std::memcpy(s.data() + 3, "XYZ", 3);
    expected.append("XYZ");
    CHECK(s == expected);
    s.resize(2);
    CHECK(s == expected.substr(0, 2));
    CHECK(s.c_str()[s.size()] == '\0');
}

TEST_CASE("[characterization][strings] clear retains storage and reset releases it") {
    co::string s("abc");
    const auto cap = s.capacity();
    s.clear();
    CHECK(s.empty());
    CHECK(s.capacity() == cap);
    s.reset();
    CHECK(s.empty());
    CHECK(s.capacity() == 0);
    CHECK(s.data() == nullptr);
}

TEST_CASE("[contract][strings] copies are independent and moves preserve bytes") {
    const std::string bytes("A\0C", 3);
    co::string original(bytes);
    co::string copy(original);
    copy[0] = 'B';
    CHECK(original == bytes);
    co::string moved(std::move(copy));
    CHECK(moved == std::string("B\0C", 3));
    copy = original;
    original[2] = 'D';
    CHECK(copy == bytes);
    moved = std::move(copy);
    CHECK(moved == bytes);
}
