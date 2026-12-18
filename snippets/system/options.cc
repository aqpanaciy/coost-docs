// SPDX-License-Identifier: MIT
#include "co/flag.h"
#include "co/print.h"

// tag::declare[]
DEF_uint32(limit, 4, "Batch size", n);
// end::declare[]

int main(int argc, char** argv) {
    // tag::options[]
    auto args = flag::parse(argc, argv);
    co::println("limit=", FLG_limit, " inputs=", args.size());
    // end::options[]
}
