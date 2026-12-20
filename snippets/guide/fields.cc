// SPDX-License-Identifier: MIT
#include "co/string.h"
#include "co/print.h"

int main() {
    // tag::fields[]
    co::string line("[A,,B,]");
    line.remove_outer(1);
    const auto fields = co::split(line, ',');
    if (fields.size() != 3 || !fields[1].empty()) return 1;
    co::println("count=", fields.size(), " last=", fields.back());
    // end::fields[]
}
