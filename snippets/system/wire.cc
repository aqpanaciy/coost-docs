// SPDX-License-Identifier: MIT
#include "co/base64.h"
#include "co/byte_order.h"
#include "co/print.h"
#include <cstring>

int main() {
    // tag::wire[]
    const uint32 n = co::hton32(258);
    auto text = co::base64_encode(&n, sizeof n);
    auto bytes = co::base64_decode(text);
    if (bytes.size() != sizeof n) return 1;
    uint32 copy;
    std::memcpy(&copy, bytes.data(), sizeof copy);
    co::println(text, " -> ", co::ntoh32(copy));
    // end::wire[]
}
