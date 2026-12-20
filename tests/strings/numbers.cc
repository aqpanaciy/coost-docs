// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <cerrno>
#include <limits>
#include <string>

namespace {
constexpr int range_error = ERANGE;
template<class T>
void check_integer_text() {
    for (T value : {T(0), std::numeric_limits<T>::min(), std::numeric_limits<T>::max()}) {
        const auto expected = std::to_string(value);
        CAPTURE(expected);
        CHECK(co::to_string(value) == expected);
    }
}

// Use the same input bytes for all three overloads. A stale error must be cleared.
template<class Parse, class T>
void check_parse(Parse parse, const std::string& bytes, T expected, int code = 0) {
    CAPTURE(bytes);
    auto check = [&](const auto& input) {
        int error = -1;
        const auto result = parse(input, &error);
        CHECK(error == code);
        CHECK(result == expected);
    };
    check(bytes.c_str());
    check(co::string(bytes));
    check(bytes);
}

template<class Parse>
void check_signed32(Parse parse) {
    check_parse(parse, "-2147483648", -2147483647 - 1);
    check_parse(parse, "2147483647", 2147483647);
    check_parse(parse, "-2147483649", 0, ERANGE);
    check_parse(parse, "2147483648", 0, ERANGE);
}

template<class Parse>
void check_integer_syntax(Parse parse) {
    check_parse(parse, "0", 0u);
    check_parse(parse, "0x10", 16u);
    check_parse(parse, "2K", 2048u);
    check_parse(parse, "12z", 0u, EINVAL);
    check_parse(parse, std::string("42\0junk", 7), 42u);
}

constexpr auto signed_int = [](const auto& s, int* e) { return co::stoi(s, e); };
constexpr auto signed32 = [](const auto& s, int* e) { return co::stoi32(s, e); };
constexpr auto signed64 = [](const auto& s, int* e) { return co::stoi64(s, e); };
constexpr auto unsigned32 = [](const auto& s, int* e) { return co::stou32(s, e); };
constexpr auto unsigned64 = [](const auto& s, int* e) { return co::stou64(s, e); };
constexpr auto real = [](const auto& s, int* e) { return co::stod(s, e); };
}

TEST_CASE("[contract][strings] integer output respects the width of each native type") {
    check_integer_text<int>();
    check_integer_text<unsigned int>();
    check_integer_text<long>();
    check_integer_text<unsigned long>();
    check_integer_text<long long>();
    check_integer_text<unsigned long long>();
}

TEST_CASE("[characterization][strings] scalar text and decimal precision in ad332dd") {
    co::string text;
    text << true << '/' << false << '/' << -1.25f << '/' << 3.125;
    CHECK(text == "true/false/-1.25/3.125");
    CHECK(co::to_string(true) == "true");
    CHECK(co::to_string(false) == "false");
    CHECK(co::to_string(-1.25f) == "-1.25");
    CHECK(co::to_string(3.125) == "3.125");
    const co::decimal field(1.239, 2);
    CHECK(field.v == 1.239);
    CHECK(field.n == 2);
    text.clear();
    text << field;
    CHECK(text == "1.23");
}

TEST_CASE("[contract][strings] signed parsing checks both bounds and resets errors") {
    check_signed32(signed_int);
    check_signed32(signed32);
    check_parse(signed64, "-9223372036854775808", -9223372036854775807LL - 1);
    check_parse(signed64, "9223372036854775807", 9223372036854775807LL);
    check_parse(signed64, "-9223372036854775809", 0, ERANGE);
    check_parse(signed64, "9223372036854775808", 0, ERANGE);
    check_integer_syntax(signed_int);
    check_integer_syntax(signed32);
    check_integer_syntax(signed64);
}

TEST_CASE("[contract][strings] unsigned parsing checks width and scale before conversion") {
    check_integer_syntax(unsigned32);
    check_integer_syntax(unsigned64);
    check_parse(unsigned32, "4294967295", 4294967295u);
    check_parse(unsigned32, "4294967296", 0u, ERANGE);
    check_parse(unsigned32, "4194304K", 0u, ERANGE);
    check_parse(unsigned64, "18446744073709551615", 18446744073709551615ULL);
    check_parse(unsigned64, "18446744073709551616", 0u, ERANGE);
    check_parse(unsigned64, "18014398509481984K", 0u, ERANGE);
}

TEST_CASE("[characterization][strings] negative unsigned input in ad332dd") {
    check_parse(unsigned32, "-1", 4294967295u);
    check_parse(unsigned64, "-1", 18446744073709551615ULL);
}

TEST_CASE("[regression][strings] narrowing a positive uint64 maximum must report overflow") {
    int error = 0;
    co::stou32("18446744073709551615", &error);
    CHECK(error == range_error);
}

TEST_CASE("[regression][strings] scaling a positive uint64 maximum must report overflow") {
    int error = 0;
    co::stou64("18446744073709551615K", &error);
    CHECK(error == range_error);
}

TEST_CASE("[contract][strings] boolean words and digits distinguish false from failure") {
    const auto boolean = [](const auto& s, int* e) { return co::stob(s, e); };
    check_parse(boolean, "true", true);
    check_parse(boolean, "1", true);
    check_parse(boolean, "false", false);
    check_parse(boolean, "0", false);
    check_parse(boolean, "yes", false, EINVAL);
    check_parse(boolean, std::string("true\0x", 6), true);
}

TEST_CASE("[contract][strings] real parsing distinguishes syntax from range errors") {
    check_parse(real, "-1.25", -1.25);
    check_parse(real, "1e2", 100.0);
    check_parse(real, "0", 0.0);
    check_parse(real, "1.2x", 0.0, EINVAL);
    check_parse(real, "1e999", 0.0, ERANGE);
    check_parse(real, std::string("1.5\0x", 5), 1.5);
}

TEST_CASE("[characterization][strings] empty numeric input in ad332dd") {
    check_parse(signed_int, "", 0);
    check_parse(signed32, "", 0);
    check_parse(signed64, "", 0);
    check_parse(unsigned32, "", 0u);
    check_parse(unsigned64, "", 0u);
    check_parse(real, "", 0.0);
}
