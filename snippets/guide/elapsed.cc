// SPDX-License-Identifier: MIT
#include "co/time.h"
#include "co/print.h"

int main() {
    // tag::elapsed[]
    co::timer watch;
    watch.restart();
    auto begin = co::mono_time.us();
    time::sleep(1);
    if (co::mono_time.us() < begin || watch.us() < 0) return 1;
    co::println("timer ready");
    // end::elapsed[]
}
