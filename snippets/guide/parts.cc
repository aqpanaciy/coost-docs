// SPDX-License-Identifier: MIT
#include "co/path.h"
#include "co/print.h"

int main() {
    // tag::parts[]
    auto pair = path::split("cache/log.txt");
    if (pair.first != "cache/" || pair.second != "log.txt")
        return 1;
    co::println("base=", path::base(pair.second),
                " ext=", path::ext(pair.second));
    // end::parts[]
}
