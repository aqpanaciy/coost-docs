// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/print.h"

int main() {
    // tag::snapshot[]
    auto values = json::array();
    values.push_back(1).push_back(2).push_back(3);
    auto copy = values.dup();
    values.erase(0);
    copy.remove(0);
    if (values.array_size() != 2 || copy.size() != 2) return 1;
    co::println("original=", values.get(0).as_int(),
                " copy=", copy.get(0).as_int());
    // end::snapshot[]
}
