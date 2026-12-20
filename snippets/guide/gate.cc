// SPDX-License-Identifier: MIT
#include "co/thread.h"
#include "co/print.h"

int main() {
    // tag::gate[]
    co::sync_event gate(true, true);
    gate.wait();
    gate.reset();
    if (gate.wait(5)) return 1;
    co::println("reset=true");
    // end::gate[]
}
