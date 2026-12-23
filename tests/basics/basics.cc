// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/all.h"
#include <climits>
#include <type_traits>

namespace {
template<class S, class U>
void widths(size_t bits) {
    CHECK(sizeof(S) * CHAR_BIT == bits);
    CHECK(sizeof(U) * CHAR_BIT == bits);
    CHECK(std::is_signed_v<S>);
    CHECK(std::is_unsigned_v<U>);
}
}

TEST_CASE("[contract][basics] integer aliases match their widths and signs") {
    widths<int8, uint8>(8);
    widths<int16, uint16>(16);
    widths<int32, uint32>(32);
    widths<int64, uint64>(64);
}

TEST_CASE("[contract][basics] architecture matches the target") {
#if defined(__arch64) && !defined(__arch32)
    static_assert(__arch64 == 1 && sizeof(size_t) * CHAR_BIT == 64);
    CHECK(sizeof(size_t) * CHAR_BIT == 64);
#elif defined(__arch32) && !defined(__arch64)
    static_assert(__arch32 == 1 && sizeof(size_t) * CHAR_BIT == 32);
    CHECK(sizeof(size_t) * CHAR_BIT == 32);
#else
#error Expected exactly one architecture macro
#endif
#if defined(_WIN64) || (defined(__linux__) && defined(__x86_64__))
    CHECK(sizeof(void*) == 8);
    CHECK(sizeof(size_t) == 8);
#endif
}

TEST_CASE("[characterization][basics] umbrella header exposes printing with distinct line endings") {
    // The parent checks both streams after the child exits.
    co::print("A").flush();
    co::println("B");
    co::println(42);
    CHECK(std::ferror(stderr) == 0);
}
