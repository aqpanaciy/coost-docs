// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/benchmark.h"
#include <string>

namespace {
// BM_add in dd7760f expects the parameter name supplied by BM_group.
// Use a local group to inspect the results without parsing rounded times.
void measure(co::bm::Group& _co_bmg_) {
    int value = 42;
    // tag::subgroups[]
    BM_add(first)  { BM_use(value); }
    BM_add(second) { BM_use(value); }
    BM_sub_group_begin
    BM_add(third)  { BM_use(value); }
    BM_add(fourth) { BM_use(value); }
    // end::subgroups[]
}
}

TEST_CASE("[characterization][tools] subgroup resets the baseline once in dd7760f") {
    bool enabled = true;
    co::bm::Group group("pairs", measure, enabled);
    group.f(group);
    REQUIRE(group.res.size() == 4);
    const char* names[] = {"first", "second", "third", "fourth"};
    const bool baseline[] = {true, false, true, false};
    for (int i = 0; i < 4; ++i) {
        CAPTURE(i);
        CHECK(std::string(group.res[i].bm) == names[i]);
        CHECK(group.res[i].as_bench == baseline[i]);
    }
}
