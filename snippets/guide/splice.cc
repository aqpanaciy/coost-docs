// SPDX-License-Identifier: MIT
#include "co/clist.h"
#include "co/print.h"

int main() {
    // tag::splice[]
    co::clink a{}, b{};
    co::clist left{}, right{};
    left.push_front(&a);
    right.push_front(&b);
    left.push_back(right);
    if (!right.empty() || left.back() != &b) return 1;
    left.move_front(&b);
    if (left.front() != &b) return 2;
    int n = 0;
    left.for_each([&](co::clink*) { ++n; });
    left.clear();
    co::println("nodes=", n);
    // end::splice[]
}
