// SPDX-License-Identifier: MIT
#include "co/stl.h"
#include "co/print.h"

int main() {
    // tag::counts[]
    co::deque<int> queue{4, 2, 4};
    co::map<int, int> counts;
    while (!queue.empty()) {
        ++counts[queue.front()];
        queue.pop_front();
    }
    co::println("2=", counts.at(2), " 4=", counts.at(4));
    // end::counts[]
    return counts.size() == 2 && counts.at(2) == 1 && counts.at(4) == 2 ? 0 : 1;
}
