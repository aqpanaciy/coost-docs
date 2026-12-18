// SPDX-License-Identifier: MIT
#include "co/align.h"
#include "co/defer.h"
#include "co/mem.h"
#include "co/print.h"
#include <cstring>

int main() {
    // tag::buffer[]
    size_t size = co::align_up<64>(size_t{70});
    auto* data = static_cast<char*>(co::zalloc(size, 64));
    if (!data) return 1;
    defer(co::free(data, size));

    std::memcpy(data, "CO", 2);
    const size_t next = 512;
    auto* grown = static_cast<char*>(co::realloc(data, size, next));
    if (!grown) return 1;
    data = grown;
    size = next;
    co::println("bytes=", size, " prefix=", data[0], data[1]);
    // end::buffer[]
    return std::memcmp(data, "CO", 2) == 0 ? 0 : 1;
}
