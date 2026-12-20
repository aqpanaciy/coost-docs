// SPDX-License-Identifier: MIT
#include "co/atomic.h"
#include "co/print.h"

int main() {
    // tag::mask[]
    unsigned bits = 1;
    auto old = co::atomic_fetch_or(&bits, 4u);
    auto now = co::atomic_and(&bits, ~1u);
    if (!co::atomic_bool_cas(&bits, 4u, 0u)) return 1;
    if (co::atomic_load(&bits) != 0) return 2;
    co::println("old=", old, " new=", now);
    // end::mask[]
}
