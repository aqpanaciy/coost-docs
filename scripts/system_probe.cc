// SPDX-License-Identifier: MIT
#include "co/assert.h"
#include "co/flag.h"
#include "co/log.h"
#include <cstdio>
#include <cstring>

DEF_uint32(probe_limit, 4, "Probe limit", q);

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    if (std::strcmp(argv[1], "assert") == 0) {
        runtime_assert(false, "assert-marker");
    } else if (std::strcmp(argv[1], "check") == 0) {
        // tag::check[]
        log::check(false, "check-marker");
        // end::check[]
    } else if (std::strcmp(argv[1], "invalid") == 0) {
        char bad[] = "--probe_limit=wrong-number";
        argv[1] = bad;
        flag::parse(argc, argv);
    }
    std::puts("unexpected return");
    return 3;
}
