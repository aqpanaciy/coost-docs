// SPDX-License-Identifier: MIT
#include "co/closure.h"
#include "co/print.h"

int main() {
    // tag::callbacks[]
    int sum = 0;
    auto add = [&sum](int n) { sum += n; };
    int step = 3;
    co::closure repeat(add, step);
    co::once_closure finish(add, 1);
    step = 8;
    repeat();
    repeat();
    finish();
    co::println("sum=", sum);
    // end::callbacks[]
}
