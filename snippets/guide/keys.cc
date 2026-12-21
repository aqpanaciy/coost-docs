// SPDX-License-Identifier: MIT
#include "co/stl.h"
#include "co/print.h"

int main() {
    // tag::keys[]
    char first[] = "id", second[] = "id";
    co::hash_map<const char*, int> ids;
    ids[first] = 3;
    ids[second] += 5;
    co::priority_queue<int> pending;
    pending.push(2);
    pending.push(ids.at(first));
    co::string order;
    order << pending;
    if (pending.size() != 2 || order != "[8,2]") return 1;
    co::println("keys=", ids.size(), " top=", pending.top(),
                " order=", order);
    // end::keys[]
}
