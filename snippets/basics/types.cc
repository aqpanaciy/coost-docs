// SPDX-License-Identifier: MIT
#include "co/def.h"
#include "co/print.h"
#include <climits>

int main() {
    // tag::types[]
    #if defined(__arch64)
    constexpr int bits = 64;
    #elif defined(__arch32)
    constexpr int bits = 32;
    #endif
    static_assert(sizeof(size_t) * CHAR_BIT == bits);
    uint32 count = 42;
    co::println("size_t=", bits, " count=", count);
    // end::types[]
}
