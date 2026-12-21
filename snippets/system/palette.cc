// SPDX-License-Identifier: MIT
#include "co/print.h"

int main() {
    // tag::palette[]
    using c = co::color;
    co::println(c::deflt("job "), c::red("failed "), c::green("ok "),
                c::yellow("retry "), c::blue("queued "), c::magenta("hold "),
                c::cyan("idle "), c::bold("done"));
    // end::palette[]
}
