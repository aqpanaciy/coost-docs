// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>

namespace {
// d5254ea addressed a gap in test coverage. A test of a terminated suffix
// cannot detect truncation in the counted overload. Check both after growth
// and with spare storage, including a suffix with an embedded zero.
void check_suffix(bool with_length, bool spare) {
    const std::string input("ABCDEF");
    const auto expected = input + input.substr(2);
    co::string s(input);
    if (spare) s.reserve(32);
    const auto before = s.capacity();
    REQUIRE((before > expected.size()) == spare);

    if (with_length) {
        s.append(s.data() + 2, s.size() - 2);
    } else {
        s.c_str();
        s.append(s.data() + 2);
    }

    CHECK(s == expected);
    if (spare) {
        CHECK(s.capacity() == before);
    } else {
        CHECK(s.capacity() > before);
    }
}
}

TEST_CASE("[regression][strings] explicit suffix with spare capacity") {
    check_suffix(true, true);
}

TEST_CASE("[regression][strings] explicit suffix with growth") {
    check_suffix(true, false);
}

TEST_CASE("[regression][strings] terminated suffix with spare capacity") {
    check_suffix(false, true);
}

TEST_CASE("[regression][strings] terminated suffix with growth") {
    check_suffix(false, false);
}

TEST_CASE("[regression][strings] a zero inside the suffix distinguishes the overloads") {
    co::string bytes("ABC\0D", 5);
    co::string text(bytes);
    bytes.append(bytes.data() + 2, bytes.size() - 2);
    text.c_str();
    text.append(text.data() + 2);
    CHECK(bytes == std::string("ABC\0DC\0D", 8));
    CHECK(text == std::string("ABC\0DC", 6));
}
