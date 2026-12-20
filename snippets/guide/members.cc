// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/print.h"

int main() {
    // tag::members[]
    auto obj = json::object();
    obj.add_member("red", 3).add_member("blue", 4);
    int total = 0;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (!it.key() || !it.value().is_int()) return 1;
        total += it.value().as_int();
    }
    co::println("sum=", total);
    // end::members[]
}
