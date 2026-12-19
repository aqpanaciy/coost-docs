// SPDX-License-Identifier: MIT
#include "co/thread.h"
#include "co/atomic.h"
#include "co/print.h"

int main() {
    // tag::workers[]
    co::sync_event start(true, false);
    int count = 0;
    std::thread worker([&] {
        if (start.wait(2000)) co::atomic_inc(&count);
    });
    start.notify_all();
    worker.join();
    int old = co::atomic_cas(&count, 1, 5);
    co::println("old=", old, " count=", co::atomic_load(&count));
    // end::workers[]
}
