// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include "co/print.h"

int main() {
    // tag::pageblock[]
    constexpr size_t n = 4096;
    auto* p = static_cast<unsigned char*>(co::valloc(n));
    if (!p) return 1;
    const bool zero = p[0] == 0 && p[n - 1] == 0;
    co::vfree(p, n);
    co::println("zero=", zero);
    // end::pageblock[]
}
