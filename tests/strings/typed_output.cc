// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <limits>
#include <string>

namespace {
std::string bytes(const co::string& value) {
    return value.empty() ? std::string{} : std::string(value.data(), value.size());
}

// Selecting a function pointer requires the declared parameter type.
template<class T>
void insert(co::string& dst, T value) {
    co::string& (co::string::*put)(T) noexcept = &co::string::operator<<;
    CHECK(&(dst.*put)(value) == &dst);
}

template<class T>
void check_bytes() {
    co::string dst(":");
    for (int i = 0; i < 2; ++i) {
        insert(dst, T(65));
        insert(dst, T(0));
    }
    CHECK(bytes(dst) == std::string(":A\0A\0", 5));
}

template<class T>
void check_pointer() {
    const T text[] = {65, 0, 66, 0};
    co::string dst(":");
    insert(dst, text);
    insert(dst, text);
    CHECK(bytes(dst) == ":AA");
    CHECK(std::string(reinterpret_cast<const char*>(text), 4) == std::string("A\0B\0", 4));
}

template<class T>
void check_decimal() {
    using bounds = std::numeric_limits<T>;
    co::string dst(":");
    std::string expected(":");
    for (T value : {(bounds::min)(), T(0), (bounds::max)()}) {
        insert(dst, value);
        expected += std::to_string(value);
        CHECK(bytes(dst) == expected);
    }
}
}

TEST_CASE("[contract][strings] signed and unsigned byte values append one byte each") {
    check_bytes<signed char>();
    check_bytes<unsigned char>();
}

TEST_CASE("[contract][strings] byte pointers stop at the first zero") {
    check_pointer<signed char>();
    check_pointer<unsigned char>();
}

TEST_CASE("[contract][strings] integer widths preserve decimal limits") {
    check_decimal<short>();
    check_decimal<unsigned short>();
    check_decimal<long>();
    check_decimal<unsigned long>();
    check_decimal<long long>();
    check_decimal<unsigned long long>();
}
