// SPDX-License-Identifier: MIT
#include "co/stl.h"
#include "co/print.h"

int main() {
    // tag::render_values[]
    const co::vector<int> jobs{2, 1, 2};
    const co::set<int> keys{2, 1, 2};
    const co::map<int, int> counts{{2, 8}, {1, 7}};
    co::string line;
    line << jobs << ' ' << keys << ' ' << counts;
    co::println(line);
    // end::render_values[]
    return line == "[2,1,2] {1,2} {1:7,2:8}" ? 0 : 1;
}
