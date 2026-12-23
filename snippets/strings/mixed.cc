// SPDX-License-Identifier: MIT
#include "co/print.h"
#include <string>

int main() {
    // tag::mixed[]
    const co::string key("a\0b", 3);
    const std::string limit("a\0c", 3);
    const auto joined = limit + key;
    co::println("before=", key < limit, " bytes=", joined.size());
    // end::mixed[]
    return key < limit && limit > key && joined.size() == 6 ? 0 : 1;
}
