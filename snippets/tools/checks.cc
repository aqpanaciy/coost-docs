// SPDX-License-Identifier: MIT
#include "co/unitest.h"

// tag::suite[]
DEF_bool(inject, false, "intentionally fail the byte count");

DEF_test(packet) {
    DEF_case(length) {
        const int bytes = FLG_inject ? 2 : 3;
        EXPECT_EQ(bytes, 3);
        EXPECT_NE(bytes, 0);
        EXPECT_GE(bytes, 2);
        EXPECT_LE(bytes, 3);
        EXPECT_GT(bytes, 1);
        EXPECT_LT(bytes, 4);
    }
}

DEF_test(queue_size) {
    DEF_case(empty) {
        co::vector<int> queue;
        EXPECT(queue.empty());
    }
}

int main(int argc, char** argv) {
    flag::parse(argc, argv);
    return co::run_unitests() != 0;
}
// end::suite[]
