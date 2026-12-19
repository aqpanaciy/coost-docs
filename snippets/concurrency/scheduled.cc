// SPDX-License-Identifier: MIT
#include "co/tasked.h"
#include "co/thread.h"
#include "co/print.h"

int main() {
    // tag::scheduled[]
    co::sync_event ready;
    co::tasked jobs;
    jobs.run_in([&] { ready.notify_one(); }, 0);
    bool ran = ready.wait(3000);
    jobs.stop();
    co::println("completed=", ran);
    // end::scheduled[]
}
