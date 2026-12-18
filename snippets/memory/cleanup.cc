// SPDX-License-Identifier: MIT
#include "co/defer.h"
#include "co/print.h"
#include <string>

int main() {
    // tag::cleanup[]
    std::string log;
    auto run = [&](bool stop) {
        defer(log += 'A');
        defer(log += 'B');
        if (stop) return;
        log += 'C';
    };
    run(false);
    log += '/';
    run(true);
    co::println(log);
    // end::cleanup[]
    return log == "CBA/BA" ? 0 : 1;
}
