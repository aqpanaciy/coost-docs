// SPDX-License-Identifier: MIT
#include "co/print.h"

int main() {
    // tag::bright[]
    using c = co::color;
    for (int i = 0; i < 2; ++i) {
        co::println(c::bright_red("R"), c::bright_green("G"),
                    c::bright_yellow("Y"), c::bright_blue("B"),
                    c::bright_magenta("M"), c::bright_cyan("C"));
    }
    // end::bright[]
}
