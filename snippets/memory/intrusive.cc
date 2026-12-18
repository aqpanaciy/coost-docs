// SPDX-License-Identifier: MIT
#include "co/clist.h"
#include "co/print.h"

int main() {
    // tag::intrusive[]
    struct Job : co::clink { int id; };
    Job a{{}, 1}, b{{}, 2}, c{{}, 3};
    co::clist jobs;
    jobs.push_back(&a);
    jobs.push_back(&b);
    jobs.push_back(&c);
    jobs.erase(&b);
    while (!jobs.empty()) {
        auto* job = static_cast<Job*>(jobs.pop_front());
        co::println(job->id);
    }
    // end::intrusive[]
    return jobs.empty() && b.id == 2 ? 0 : 1;
}
