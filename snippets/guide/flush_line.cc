// SPDX-License-Identifier: MIT
#include "co/print.h"

int main() {
    // tag::flush_line[]
    auto& stream = co::print("ready");
    stream.flush();
    co::println();
    // end::flush_line[]
}
