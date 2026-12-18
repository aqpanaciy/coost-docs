// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::format[]
    co::string line;
    line << "id=" << 7 << " value=" << co::decimal(1.239, 2);
    char buffer[32];
    const int n = co::dtoa(3.125, buffer);
    co::string exact(buffer, n);
    co::println(line, " raw=", exact);
    // end::format[]
    return line == "id=7 value=1.23" && exact == "3.125" ? 0 : 1;
}
