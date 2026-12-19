// SPDX-License-Identifier: MIT
#include "co/co.h"
#include "co/flag.h"
#include <queue>
#include "co/print.h"

int main(int argc, char** argv) {
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv, true);
    // tag::mailbox[]
    co::mutex lock;
    co::event ready;
    co::wait_group done(2);
    std::queue<int> queue;
    co::go([&, done] {
        {
            co::mutex_guard guard(lock);
            queue.push(17);
        }
        ready.notify_one();
        done.done();
    });
    int value = 0;
    co::go([&, done] {
        if (ready.wait(2000)) {
            co::mutex_guard guard(lock);
            value = queue.front();
            queue.pop();
        }
        done.done();
    });
    done.wait();
    co::println("value=", value);
    // end::mailbox[]
}
