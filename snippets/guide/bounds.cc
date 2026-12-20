// SPDX-License-Identifier: MIT
#include "co/def.h"
#include "co/align.h"
#include "co/print.h"

int main() {
    // tag::bounds[]
    alignas(16) char block[32]{};
    auto* first = co::align_up<16>(block + 1);
    if (first != block + 16) return 1;
    if (co::align_down(block + 7, 16) != block) return 2;
    static_assert(co::max_uint8 == 255);
    co::println("aligned=", int(first - block));
    // end::bounds[]
}
