// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>

namespace {
std::string fold_ascii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    }
    return text;
}

struct Search {
    std::string text;
    std::string pattern;
};

const Search cases[] = {
    {"aaaabba", "Bba"},
    {"abABa", "ABA"},
    {"ababa", "aba"},
    {"xxAbC", "abc"},
    {"abc", "abD"},
    {"abc", "abcd"},
    {"", "a"},
    {"a", "A"},
    {std::string("a\0xA\0b", 6), std::string("a\0B", 3)},
    {std::string("a\0ba\0b", 6), std::string("\0b", 2)},
    {std::string("A\0B", 3), std::string(1, '\0')},
    {std::string(64, 'a') + "Bc", std::string(31, 'A') + "bc"},
    {std::string(65, 'x'), std::string(32, 'x')},
};

// Compare addresses directly, including nullptr on a miss. Never subtract
// a pointer from the buffer until its origin is known.
const void* at_match(const std::string& text, size_t pos) {
    return pos == std::string::npos ? nullptr : text.data() + pos;
}

int sign(int value) {
    return (value > 0) - (value < 0);
}
}

TEST_CASE("[contract][strings] ifind distinguishes counted and terminated patterns at every start") {
    for (const auto& test : cases) {
        const co::string value(test.text);
        const co::string owned(test.pattern);
        const auto text = fold_ascii(test.text);
        const auto pattern = fold_ascii(test.pattern);
        const std::string terminated(pattern.c_str());
        for (size_t pos = 0; pos <= text.size() + 1; ++pos) {
            CAPTURE(test.text.size());
            CAPTURE(test.pattern.size());
            CAPTURE(pos);
            const auto expected = text.find(pattern, pos);
            CHECK(value.ifind(test.pattern.data(), pos, test.pattern.size()) == expected);
            CHECK(value.ifind(test.pattern, pos) == expected);
            CHECK(value.ifind(owned, pos) == expected);
            if (!terminated.empty()) {
                CHECK(value.ifind(test.pattern.c_str(), pos) == text.find(terminated, pos));
            }
        }
    }
}

TEST_CASE("[contract][strings] ifind locates single bytes including zero at every start") {
    const std::string bytes("aA\0zZ\0b", 7);
    const co::string value(bytes);
    const auto text = fold_ascii(bytes);
    for (char c : {'A', 'a', '\0', 'z', 'B', 'x'}) {
        CAPTURE(int(c));
        const char expected = fold_ascii(std::string(1, c))[0];
        for (size_t pos = 0; pos <= bytes.size() + 1; ++pos) {
            CAPTURE(pos);
            CHECK(value.ifind(c, pos) == text.find(expected, pos));
        }
    }
}

TEST_CASE("[contract][strings] memory searches return the first or last matching address") {
    for (const auto& test : cases) {
        const auto& text = test.text;
        const auto& pattern = test.pattern;
        CAPTURE(text.size());
        CAPTURE(pattern.size());
        const auto folded = fold_ascii(text).find(fold_ascii(pattern));
        CHECK(co::memmem(text.data(), text.size(), pattern.data(), pattern.size())
              == at_match(text, text.find(pattern)));
        CHECK(co::memrmem(text.data(), text.size(), pattern.data(), pattern.size())
              == at_match(text, text.rfind(pattern)));
        CHECK(co::memimem(text.data(), text.size(), pattern.data(), pattern.size())
              == at_match(text, folded));
    }
}

TEST_CASE("[contract][strings] reverse byte search respects the supplied prefix length") {
    const std::string text("a\0b0123456789a\0b", 16);
    for (size_t n = 0; n <= text.size(); ++n) {
        CAPTURE(n);
        for (char c : {'a', '\0', 'b', 'x'}) {
            CAPTURE(int(c));
            const auto expected = text.substr(0, n).rfind(c);
            CHECK(co::memrchr(text.data(), c, n) == at_match(text, expected));
        }
    }
}

TEST_CASE("[contract][strings] memory comparison orders prefixes and bytes past zero") {
    const std::string samples[] = {"", "A", "AB", "B", std::string("A\0", 2),
        std::string("A\0B", 3), std::string("A\0C", 3), std::string(1, char(0xff))};
    for (const auto& left : samples) {
        for (const auto& right : samples) {
            CAPTURE(left.size());
            CAPTURE(right.size());
            CHECK(sign(co::memcmp(left.data(), left.size(), right.data(), right.size()))
                  == sign(left.compare(right)));
        }
    }
}
