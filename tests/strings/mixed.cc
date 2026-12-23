// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>

namespace {
const std::string samples[] = {"", "a", "ab", "b", std::string("a\0b", 3), std::string("a\0c", 3)};

std::string snapshot(const co::string& s) {
    return s.empty() ? std::string{} : std::string(s.data(), s.size());
}

template<class L, class R>
void compare(const L& a, const R& b, const std::string& x, const std::string& y) {
    using Predicate = bool (*)(const L&, const R&) noexcept;
    const Predicate ne = co::operator!=, lt = co::operator<, gt = co::operator>;
    const Predicate le = co::operator<=, ge = co::operator>=;
    CHECK(ne(a, b) == (x != y));
    CHECK(lt(a, b) == (x < y));
    CHECK(gt(a, b) == (x > y));
    CHECK(le(a, b) == (x <= y));
    CHECK(ge(a, b) == (x >= y));
}
}

TEST_CASE("[contract][strings] mixed comparisons include bytes after zero in both orders") {
    for (const auto& x : samples) {
        for (const auto& y : samples) {
            CAPTURE(x);
            CAPTURE(y);
            const co::string a(x);
            const std::string b(y);
            compare(a, b, x, y);
            compare(b, a, y, x);
            CHECK(snapshot(a) == x);
            CHECK(b == y);
        }
    }
}

TEST_CASE("[contract][strings] mixed sums preserve the bytes of both operands") {
    co::string (*left)(const co::string&, const std::string&) noexcept = co::operator+;
    co::string (*right)(const std::string&, const co::string&) noexcept = co::operator+;
    for (const auto& x : samples) {
        for (const auto& y : samples) {
            CAPTURE(x);
            CAPTURE(y);
            const co::string a(x);
            const std::string b(y);
            CHECK(snapshot(left(a, b)) == x + y);
            CHECK(snapshot(right(b, a)) == y + x);
            CHECK(snapshot(a) == x);
            CHECK(b == y);
        }
    }
}
