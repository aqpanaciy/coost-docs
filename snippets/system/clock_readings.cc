// SPDX-License-Identifier: MIT
#include "co/os.h"
#include "co/time.h"
#include "co/print.h"

int main() {
    // tag::clock_readings[]
    co::timer elapsed;
    auto year = co::now.str("%Y");
    auto program = os::exename();
    if (year.size() != 4 || program.empty()) return 1;
    if (elapsed.ns() < 0) return 2;
    co::println("calendar and timer ready");
    // end::clock_readings[]
}
