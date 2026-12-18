// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include <cstdio>

int main() {
    // tag::lifetime[]
    struct Record {
        ~Record() { std::puts("destroyed"); }
    };
    co::make_static<Record>();
    std::puts("leaving main");
    // end::lifetime[]
}
