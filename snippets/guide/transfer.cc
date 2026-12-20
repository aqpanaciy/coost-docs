// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include "co/print.h"
#include <utility>

int main() {
    // tag::transfer[]
    auto a = co::make_unique<int>(9);
    auto b = std::move(a);
    if (a || !b || *b != 9) return 1;
    auto shared = co::make_shared<int>(*b);
    auto copy = shared;
    b.reset();
    if (copy.get() != shared.get()) return 2;
    co::println("value=", *copy, " owners=", copy.ref_count());
    // end::transfer[]
}
