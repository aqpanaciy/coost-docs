// SPDX-License-Identifier: MIT
#include "co/co.h"
#include "co/flag.h"
#include "co/print.h"

int main(int argc, char** argv) {
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv, true);
    // tag::signal_copy[]
    co::wait_group done;
    co::mutex lock;
    int value = 0;
    done.add();
    co::go([done, lock, &value] {
        {
            co::mutex_guard guard(lock);
            value = 42;
        }
        done.done();
    });
    done.wait();
    co::println("value=", value);
    // end::signal_copy[]
}
