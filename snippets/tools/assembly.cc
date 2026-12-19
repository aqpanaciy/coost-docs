// SPDX-License-Identifier: MIT
#include "co/benchmark.h"
#include "co/print.h"

// tag::build[]
co::string pieces() {
    co::string s("id=");
    s.append("42");
    return s;
}

co::string formatted() {
    co::string s;
    s << "id=" << 42;
    return s;
}
// end::build[]

// tag::measure[]
BM_group(assembly) {
    BM_add(append) {
        auto s = pieces();
        BM_use(s);
    }
    BM_add(stream) {
        auto s = formatted();
        BM_use(s);
    }
}

int main() {
    const auto value = pieces();
    if (value != "id=42" || formatted() != value) return 1;
    co::println("verified ", value);
    co::run_benchmarks();
}
// end::measure[]
