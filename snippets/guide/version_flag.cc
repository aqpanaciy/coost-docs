// SPDX-License-Identifier: MIT
#include "co/flag.h"
#include "co/print.h"

DEF_int32(batch, 1, "batch size");

int main(int argc, char** argv) {
    // tag::version_flag[]
    flag::set_program_version("1.0");
    if (!flag::set_value("batch", "7")) return 1;
    flag::parse(argc, argv, true);
    co::println("batch=", FLG_batch);
    // end::version_flag[]
}
