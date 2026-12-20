// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::byte-search[]
    const co::string data("a\0xA\0b", 6);
    const char pattern[] = "a\0B";
    const auto prefix = data.ifind(pattern, 0);
    const auto full = data.ifind(pattern, 0, 3);
    const char* hit = co::memimem(data.data(), data.size(), pattern, 3);
    if (!hit) return 1;
    const auto offset = hit - data.data();
    co::println("prefix=", prefix, " full=", full, " offset=", offset);
    // end::byte-search[]
    return prefix == 0 && full == 3 && offset == 3 ? 0 : 2;
}
