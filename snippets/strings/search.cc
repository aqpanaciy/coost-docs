// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::search[]
    co::string route("dev/api/dev");
    const auto pos = route.find("dev", 1);
    route.replace("dev", "prod", 1);
    const auto folded = co::string("aaaabba").ifind("Bba");
    co::println("offset=", pos, " route=", route);
    // end::search[]
    return pos == 8 && folded == 4 && route.compare("prod/api/dev") == 0 ? 0 : 1;
}
