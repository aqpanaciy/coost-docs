// SPDX-License-Identifier: MIT
#include "co/co.h"
#include "co/flag.h"
#include "co/print.h"

int main(int argc, char** argv) {
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv, true);
    // tag::reuse[]
    co::pool slots([]() -> void* { return new int(0); },
                   [](void* p) { delete static_cast<int*>(p); }, 1);
    co::wait_group done(1);
    int value = 0;
    co::go([&, done] {
        { co::pool_guard<int> item(slots); *item = 19; }
        { co::pool_guard<int> item(slots); value = *item; }
        done.done();
    });
    done.wait();
    co::println("reused=", value);
    // end::reuse[]
}
