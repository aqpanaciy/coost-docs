// SPDX-License-Identifier: MIT
#include "co/assert.h"
#include "co/flag.h"
#include "co/log.h"
#include <cstdio>
#include <cstring>

DEF_uint32(probe_limit, 4, "Probe limit", q);

DEF_int32(probe_public, 19, "Always visible");

int main(int argc, char** argv) {
    if (argc == 3) {
        const auto mode = argv[1];
        // Keep generated configuration in the isolated working directory.
#ifdef _WIN32
        char program[] = "probe.exe";
#else
        char program[] = "probe";
#endif
        char* args[] = {program, argv[2], nullptr};
        if (std::strcmp(mode, "shown") == 0 || std::strcmp(mode, "hidden") == 0 ||
            std::strcmp(mode, "restored") == 0) {
            flag::set_program_version("probe-15.5");
            if (std::strcmp(mode, "shown") != 0) flag::hide("probe_limit");
            if (std::strcmp(mode, "restored") == 0) flag::unhide("probe_limit");
            flag::parse(2, args);
            return 3;
        }

        const bool ok = std::strcmp(argv[2], "pass") == 0;
        int n = 5;
        if (std::strcmp(mode, "notnull") == 0) log::check_notnull{ok ? &n : nullptr, "probe-pointer"};
        else if (std::strcmp(mode, "eq") == 0) log::check_eq{n, ok ? 5 : 6, "probe-eq"};
        else if (std::strcmp(mode, "ne") == 0) log::check_ne{n, ok ? 6 : 5, "probe-ne"};
        else if (std::strcmp(mode, "lt") == 0) log::check_lt{n, ok ? 6 : 5, "probe-lt"};
        else if (std::strcmp(mode, "le") == 0) log::check_le{n, ok ? 5 : 4, "probe-le"};
        else if (std::strcmp(mode, "gt") == 0) log::check_gt{n, ok ? 4 : 5, "probe-gt"};
        else if (std::strcmp(mode, "ge") == 0) log::check_ge{n, ok ? 5 : 6, "probe-ge"};
        else return 2;
        std::puts("completed");
        return 0;
    }
    if (argc != 2) return 2;
    if (std::strcmp(argv[1], "assert") == 0) {
        runtime_assert(false, "assert-marker");
    } else if (std::strcmp(argv[1], "check") == 0) {
        // tag::check[]
        log::check(false, "check-marker");
        // end::check[]
    } else if (std::strcmp(argv[1], "fatal") == 0) {
        log::fatal{"probe-fatal-155"};
    } else if (std::strcmp(argv[1], "invalid") == 0) {
        char bad[] = "--probe_limit=wrong-number";
        argv[1] = bad;
        flag::parse(argc, argv);
    }
    std::puts("unexpected return");
    return 3;
}
