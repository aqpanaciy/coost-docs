// SPDX-License-Identifier: MIT
#include "co/closure.h"
#include "co/print.h"

int main() {
    // tag::once[]
    int calls = 0;
    co::once_closure single([&] { ++calls; });
    co::closure twice([&] { ++calls; });
    single();
    if (single) return 1;
    twice();
    twice();
    co::println("calls=", calls);
    // end::once[]
}
