// SPDX-License-Identifier: MIT
#include "co/string.h"
#include "co/print.h"

int main() {
    // tag::tokens[]
    co::string line("  PORT=8080  ");
    line.trim();
    const auto split = line.find('=');
    if (split == co::string::npos) return 1;
    auto key = line.substr(0, split).lower();
    int error = 0;
    auto port = co::stou32(line.substr(split + 1), &error);
    if (error || port == 0 || port > 65535) return 2;
    co::println(key, "=", port);
    // end::tokens[]
}
