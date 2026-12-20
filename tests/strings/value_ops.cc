// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>

TEST_CASE("[contract][strings] predicates distinguish empty affixes from absent bytes") {
    const std::string samples[] = {"", "a", "ab", "aba", std::string("a\0b", 3)};
    for (const auto& bytes : samples) {
        const co::string value(bytes);
        CAPTURE(bytes.size());
        for (const char* pattern : {"", "a", "b", "ab", "aba", "abcd", "x"}) {
            CAPTURE(pattern);
            const std::string p(pattern);
            CHECK(value.starts_with(pattern) == (bytes.find(p) == 0));
            const bool suffix = p.size() <= bytes.size() && bytes.rfind(p) == bytes.size() - p.size();
            CHECK(value.ends_with(pattern) == suffix);
            if (!bytes.empty() || !p.empty()) {
                CHECK(value.contains(pattern) == (bytes.find(p) != std::string::npos));
            }
        }
        for (char c : {'a', 'b', 'x', '\0'}) {
            CAPTURE(int(c));
            CHECK(value.find(c) == bytes.find(c));
            CHECK(value.starts_with(c) == (!bytes.empty() && bytes.front() == c));
            CHECK(value.ends_with(c) == (!bytes.empty() && bytes.back() == c));
        }
    }
}

TEST_CASE("[regression][strings] reserving space must not change empty pattern containment") {
    co::string value;
    const auto check_empty = [](const co::string& s) {
        REQUIRE(s.empty());
        CHECK_FALSE(s.contains(""));
        CHECK(s.find("") == static_cast<size_t>(co::string::npos));
        CHECK(s.ifind("") == static_cast<size_t>(co::string::npos));
    };
    check_empty(value);
    value.reserve(16);
    check_empty(value);
    value = "abc";
    CHECK(value.contains(""));
    CHECK(value.find("") == 0);
    CHECK(value.ifind("") == 0);
    value.clear();
    check_empty(value);
}

TEST_CASE("[contract][strings] pointer output matches hexadecimal digits within the buffer") {
    int item = 0;
    const void* address = &item;
    std::ostringstream expected;
    expected << "0x" << std::hex << reinterpret_cast<std::uintptr_t>(address);
    char buffer[34];
    for (char& byte : buffer) byte = '#';
    const int count = co::ptoh(address, buffer + 1, 32);
    REQUIRE(count == static_cast<int>(expected.str().size()));
    CHECK(std::string(buffer + 1, count) == expected.str());
    CHECK(buffer[0] == '#');
    CHECK(buffer[count + 1] == '#');
    CHECK(buffer[33] == '#');
    co::string line;
    line << address << ':' << nullptr;
    CHECK(line == expected.str() + ":0x0");
    REQUIRE(co::ptoh(nullptr, buffer + 1, 32) == 3);
    CHECK(std::string(buffer + 1, 3) == "0x0");
}

TEST_CASE("[contract][strings] cat and stream insertion preserve bounded binary fields") {
    const co::string left("A\0B", 3);
    const std::string right("C\0D", 3);
    const char raw[] = {'E', '\0', 'F'};
    const std::string_view view(raw, sizeof raw);
    co::string out(">");
    CHECK(&out.cat() == &out);
    CHECK(out == ">");
    auto& chain = out << left << right << view;
    CHECK(&chain == &out);
    const std::string expected(">A\0BC\0DE\0F", 10);
    REQUIRE(out == expected);
    auto& joined = out.cat(':', view, left).cat(right);
    CHECK(&joined == &out);
    const auto combined = expected + std::string(":E\0FA\0BC\0D", 10);
    REQUIRE(out == combined);
    std::ostringstream stream;
    stream << out;
    REQUIRE(stream.good());
    CHECK(stream.str() == combined);
}

TEST_CASE("[contract][strings] concatenation on either side keeps the original bytes") {
    const std::string bytes("A\0B", 3);
    const co::string owned(bytes);
    CHECK((owned + '!') == bytes + '!');
    CHECK(('!' + owned) == '!' + bytes);
    CHECK((owned + "xy") == bytes + "xy");
    CHECK(("xy" + owned) == "xy" + bytes);
    CHECK(owned == bytes);
}

TEST_CASE("[contract][strings] comparisons respect operand order and binary lengths") {
    const std::string samples[] = {"", "a", "ab", "b", std::string("a\0b", 3), std::string("a\0c", 3)};
    for (const auto& bytes : samples) {
        const co::string value(bytes);
        for (const auto& other : samples) {
            CAPTURE(bytes.size());
            CAPTURE(other.size());
            const char* p = other.c_str();
            const std::string prefix(p);
            CHECK((other == value) == (other == bytes));
            CHECK((p == value) == (prefix == bytes));
            CHECK((p != value) == (prefix != bytes));
            CHECK((value < p) == (bytes < prefix));
            CHECK((value > p) == (bytes > prefix));
            CHECK((p < value) == (prefix < bytes));
            CHECK((p > value) == (prefix > bytes));
            CHECK((value <= p) == (bytes <= prefix));
            CHECK((value >= p) == (bytes >= prefix));
            CHECK((p <= value) == (prefix <= bytes));
            CHECK((p >= value) == (prefix >= bytes));
        }
    }
}

TEST_CASE("[contract][strings] hashed keys distinguish bytes after zero") {
    const co::string first("a\0b", 3), copy("a\0b", 3), second("a\0c", 3);
    REQUIRE(static_cast<const void*>(first.data()) != static_cast<const void*>(copy.data()));
    const std::hash<co::string> hash;
    CHECK(hash(first) == hash(copy));
    std::unordered_map<co::string, int> entries;
    entries.emplace(first, 7);
    entries.emplace(second, 9);
    REQUIRE(entries.size() == 2);
    CHECK(entries.at(copy) == 7);
    CHECK(entries.at(co::string("a\0c", 3)) == 9);
}
