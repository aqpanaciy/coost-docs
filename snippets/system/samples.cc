// SPDX-License-Identifier: MIT
#include "co/rand.h"
#include "co/print.h"

int main() {
    // tag::samples[]
    uint32 seed = 1;
    auto first = co::rand(seed);
    auto label = co::randstr("A-C0-2", 12);
    co::println("first=", first, " length=", label.size());
    // end::samples[]
}
