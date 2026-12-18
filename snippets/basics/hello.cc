// SPDX-License-Identifier: MIT
// tag::hello[]
#include "co/all.h"

int main() {
    co::print("items=").flush();
    co::println(3);
    co::println("ready");
}
// end::hello[]
