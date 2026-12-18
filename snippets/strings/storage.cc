// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"
#include <utility>

int main() {
    // tag::storage[]
    co::string s(16);
    s.append("ID");
    s.reserve(32);
    s.resize(4);
    s[2] = '4';
    s[3] = '2';
    co::string copy = s;
    copy[0] = 'X';
    co::string moved = std::move(copy);
    co::println(s, " / ", moved);
    // end::storage[]
    return s == "ID42" && moved == "XD42" ? 0 : 1;
}
