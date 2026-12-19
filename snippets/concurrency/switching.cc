// SPDX-License-Identifier: MIT
#include "co/co.h"
#include "co/flag.h"
#include "co/print.h"

int main(int argc, char** argv) {
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv, true);
    // tag::switching[]
    co::wait_group done(1);
    bool resumed = false, expired = false;
    co::go([&, done] {
        auto* self = co::coroutine();
        co::go([self] { co::resume(self); });
        co::yield();
        resumed = !co::timeout();
        co::add_timer(20);
        co::yield();
        expired = co::timeout();
        done.done();
    });
    done.wait();
    co::println("resume=", resumed, " timer=", expired);
    // end::switching[]
}
