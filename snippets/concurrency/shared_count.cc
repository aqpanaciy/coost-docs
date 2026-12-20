// SPDX-License-Identifier: MIT
#include "co/co.h"
#include "co/flag.h"
#include "co/print.h"
#include <utility>

int main(int argc, char** argv) {
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv, true);
    // tag::shared-count[]
    co::wait_group pending(2);
    auto copy = pending;
    co::wait_group second(std::move(copy));
    int subtotal = 0, tax = 0;
    co::go([&subtotal, pending] {
        subtotal = 100;
        pending.done();
    });
    co::go([&tax, second] {
        tax = 20;
        second.done();
    });
    pending.wait();
    co::println("total=", subtotal + tax);
    // end::shared-count[]
    return subtotal == 100 && tax == 20 ? 0 : 1;
}
