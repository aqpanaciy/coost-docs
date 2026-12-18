// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::self_append[]
    co::string s("ABCDEF");
    s.append(s.data() + 2, s.size() - 2);
    co::string t("ABCDEF");
    t.reserve(32);
    t.c_str();
    t.append(t.data() + 2);
    co::println(s, " / ", t);
    // end::self_append[]
    return s == "ABCDEFCDEF" && t == s ? 0 : 1;
}
