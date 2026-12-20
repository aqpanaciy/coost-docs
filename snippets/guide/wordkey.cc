// SPDX-License-Identifier: MIT
#include "co/stl.h"
#include "co/print.h"

int main() {
    // tag::wordkey[]
    co::hash_set<co::string> seen;
    co::string key("west");
    seen.insert(key);
    key.clear();
    seen.insert(co::string("west"));
    co::println("items=", seen.size());
    // end::wordkey[]
}
