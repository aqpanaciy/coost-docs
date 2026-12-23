// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include "co/print.h"
#include <memory>

int main() {
    // tag::slot[]
    using Alloc = co::stl_allocator<int>;
    using Traits = std::allocator_traits<Alloc>;
    Alloc a;
    int* slot = Traits::allocate(a, 1);
    if (!slot) return 1;
    Traits::construct(a, slot, 7);
    const int first = *slot;
    Traits::destroy(a, slot);
    Traits::construct(a, slot, 9);
    const int second = *slot;
    Traits::destroy(a, slot);
    Traits::deallocate(a, slot, 1);
    co::println(first, " -> ", second);
    // end::slot[]
    return first == 7 && second == 9 ? 0 : 1;
}
