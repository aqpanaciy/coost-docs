// SPDX-License-Identifier: MIT
#include "co/base64.h"
#include "co/print.h"

int main() {
    // tag::b64bytes[]
    const co::string input("A\0B", 3);
    auto encoded = co::base64_encode(input);
    if (co::base64_decode(encoded) != input) return 1;
    co::println("encoded=", encoded);
    // end::b64bytes[]
}
