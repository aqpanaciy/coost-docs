// SPDX-License-Identifier: MIT
#include "co/log.h"
#include "co/print.h"

int main() {
    // tag::guard_value[]
    int limit = 5;
    log::check_notnull{&limit};
    log::check_ge{limit, 1};
    log::check_le{limit, 10};
    co::println("limit=", limit);
    // end::guard_value[]
}
