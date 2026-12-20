// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <algorithm>
#include <initializer_list>
#include <string>

namespace {
void check_fields(const co::vector<co::string>& actual,
                  std::initializer_list<std::string> expected) {
    REQUIRE(actual.size() == expected.size());
    size_t i = 0;
    for (const auto& field : expected) {
        CAPTURE(i);
        CHECK(actual[i] == field);
        ++i;
    }
}

template<class Set>
void check_trim(const char* text, Set set, const char* left, const char* right, const char* both) {
    CAPTURE(text);
    const co::string source(text);
    CHECK(co::string(source).trim_left(set) == left);
    CHECK(co::string(source).trim_right(set) == right);
    CHECK(co::string(source).trim(set) == both);
    CHECK(co::trim_left(source, set) == left);
    CHECK(co::trim_right(source, set) == right);
    CHECK(co::trim(source, set) == both);
    CHECK(co::trim_left(text, set) == left);
    CHECK(co::trim_right(text, set) == right);
    CHECK(co::trim(text, set) == both);
    CHECK(source == text);
}
}

TEST_CASE("[contract][strings] wildcard matches consume the whole byte string") {
    CHECK(co::string("").match(""));
    CHECK(co::string("").match("*"));
    CHECK_FALSE(co::string("").match("?"));
    const co::string name("file-07.txt");
    CHECK(name.match("f*e-??.txt"));
    CHECK(name.match("file-07*.txt"));
    CHECK_FALSE(name.match("*.csv"));
    CHECK_FALSE(name.match("07.txt"));
    CHECK_FALSE(name.match("file-?.txt"));
    CHECK(co::string("a\0b", 3).match("a?b"));
}

TEST_CASE("[contract][strings] ASCII case conversion distinguishes copies from mutations") {
    co::string s("aZ7-b");
    CHECK(s.lower() == "az7-b");
    CHECK(s.upper() == "AZ7-B");
    CHECK(s == "aZ7-b");
    CHECK(&s.tolower() == &s);
    CHECK(s == "az7-b");
    CHECK(&s.toupper() == &s);
    CHECK(s == "AZ7-B");
}

TEST_CASE("[contract][strings] escaping and decoding preserve binary bytes") {
    const std::string raw("a\"\\\t\n\0b", 7);
    const char* encoded = R"(a\"\\\t\n\0b)";
    co::string text(raw);
    text.escape();
    CHECK(text == encoded);
    text.unescape();
    CHECK(text == raw);
    CHECK(co::string(encoded).unescape() == raw);
    CHECK(co::string("plain").escape() == "plain");
    CHECK(co::string("plain").unescape() == "plain");
}

TEST_CASE("[contract][strings] edge counts saturate without changing the source") {
    for (const std::string bytes : {"", "abcde", "abcdef"}) {
        const co::string source(bytes);
        for (size_t n = 0; n <= bytes.size() + 1; ++n) {
            CAPTURE(bytes);
            CAPTURE(n);
            const size_t k = std::min(n, bytes.size());
            const auto left = bytes.substr(k);
            const auto right = bytes.substr(0, bytes.size() - k);
            const auto both = k < right.size() ? right.substr(k) : std::string();
            CHECK(co::string(source).remove_prefix(n) == left);
            CHECK(co::string(source).remove_prefix(static_cast<int>(n)) == left);
            CHECK(co::string(source).remove_suffix(n) == right);
            CHECK(co::string(source).remove_suffix(static_cast<int>(n)) == right);
            CHECK(co::string(source).remove_outer(n) == both);
            CHECK(co::remove_prefix(source, n) == left);
            CHECK(co::remove_prefix(bytes.c_str(), n) == left);
            CHECK(co::remove_suffix(source, n) == right);
            CHECK(co::remove_suffix(bytes.c_str(), n) == right);
            CHECK(co::remove_outer(source, n) == both);
            CHECK(co::remove_outer(bytes.c_str(), n) == both);
            CHECK(source == bytes);
        }
    }
}

TEST_CASE("[contract][strings] matching affixes remove exactly one occurrence") {
    const char* text = "ababXabab";
    const co::string source(text);
    for (const char* affix : {"ab", "xy", "ababXabab!"}) {
        CAPTURE(affix);
        const bool hit = std::string(affix) == "ab";
        const char* left = hit ? "abXabab" : text;
        const char* right = hit ? "ababXab" : text;
        CHECK(co::string(source).remove_prefix(affix) == left);
        CHECK(co::string(source).remove_suffix(affix) == right);
        CHECK(co::remove_prefix(text, affix) == left);
        CHECK(co::remove_suffix(text, affix) == right);
        CHECK(co::remove_prefix(source, affix) == left);
        CHECK(co::remove_suffix(source, affix) == right);
        CHECK(source == text);
    }
    const std::string edge("x\0y", 3);
    const co::string binary(edge + "!" + edge);
    CHECK(co::string(binary).remove_prefix(edge.data(), edge.size()) == "!" + edge);
    CHECK(co::string(binary).remove_suffix(edge.data(), edge.size()) == edge + "!");
    CHECK(co::string(binary).remove_prefix(edge) == "!" + edge);
    CHECK(co::string(binary).remove_suffix(edge) == edge + "!");
    CHECK(co::string(binary).remove_prefix(co::string(edge)) == "!" + edge);
    CHECK(co::string(binary).remove_suffix(co::string(edge)) == edge + "!");
    CHECK(co::remove_prefix(binary, edge.c_str()) == std::string("\0y!", 3) + edge);
    CHECK(co::remove_suffix(binary, edge.c_str()) == binary);
    CHECK(binary == edge + "!" + edge);
}

TEST_CASE("[contract][strings] trim selects edges and preserves interior bytes") {
    check_trim("..a.b.", '.', "a.b.", "..a.b", "a.b");
    check_trim("...", '.', "", "", "");
    check_trim("", '.', "", "", "");
    check_trim(":-a:b-:", ":-", "a:b-:", ":-a:b", "a:b");
    check_trim(":-:", ":-", "", "", "");
    check_trim("", ":-", "", "", "");
    const co::string text(" \tA B\r\n");
    CHECK(co::string(text).trim() == "A B");
    CHECK(co::string(text).trim_left() == "A B\r\n");
    CHECK(co::string(text).trim_right() == " \tA B");
    CHECK(co::trim(text) == "A B");
    CHECK(co::trim_left(text) == "A B\r\n");
    CHECK(co::trim_right(text) == " \tA B");
    CHECK(text == " \tA B\r\n");
}

TEST_CASE("[contract][strings] replacement limits apply to nonoverlapping binary matches") {
    const std::string source("ababab");
    for (const auto& row : {std::string("x"), std::string("XYZ")}) {
        const co::string from("ab"), to(row);
        CHECK(co::string(source).replace(from, to, 1) == row + "abab");
        CHECK(co::string(source).replace(from, to) == row + row + row);
        CHECK(co::replace(source.c_str(), "ab", row.c_str(), 1) == row + "abab");
        CHECK(co::replace(source.c_str(), "ab", row.c_str()) == row + row + row);
    }
    CHECK(co::replace(source.c_str(), "zz", "!") == source);
    CHECK(co::string(source).replace(co::string("zz"), co::string("!")) == source);
    const std::string pair("a\0", 2), replacement("\0xy", 3);
    const std::string bytes = pair + pair;
    CHECK(co::replace(bytes.data(), bytes.size(), pair.data(), 2, replacement.data(), 3, 1)
          == replacement + pair);
    CHECK(co::replace(bytes.data(), bytes.size(), pair.data(), 2, replacement.data(), 3)
          == replacement + replacement);
    CHECK(co::string(bytes).replace(co::string(pair), co::string(replacement))
          == replacement + replacement);
    CHECK(bytes == pair + pair);
    CHECK(source == "ababab");
}

TEST_CASE("[contract][strings] split counts cuts and preserves the remaining bytes") {
    const char* text = ",a,,b";
    const co::string s(text);
    check_fields(co::split(text, ','), {"", "a", "", "b"});
    check_fields(co::split(s, ','), {"", "a", "", "b"});
    check_fields(co::split(text, ',', 1), {"", "a,,b"});
    check_fields(co::split(s, ',', 1), {"", "a,,b"});
    check_fields(co::split(s, '|'), {text});
    const co::string multi("a::::b");
    check_fields(co::split(multi, "::"), {"a", "", "b"});
    check_fields(co::split(multi.c_str(), "::", 1), {"a", "::b"});
    check_fields(co::split(multi, "::", 1), {"a", "::b"});
    const std::string bytes("a\0:b\0:c", 7);
    check_fields(co::split(bytes.data(), bytes.size(), '\0'), {"a", ":b", ":c"});
    check_fields(co::split(bytes.data(), bytes.size(), "\0:", 2), {"a", "b", "c"});
    check_fields(co::split(co::string(bytes), ':'), {std::string("a\0", 2), std::string("b\0", 2), "c"});
}

TEST_CASE("[characterization][strings] split omits a final field and ignores empty separators in ad332dd") {
    check_fields(co::split("a,,", ','), {"a", ""});
    check_fields(co::split("a::", "::"), {"a"});
    check_fields(co::split("abc", ""), {});
    check_fields(co::split(co::string("abc"), ""), {});
}
