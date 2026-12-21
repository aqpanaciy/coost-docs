// SPDX-License-Identifier: MIT
// Instantiate one formatting overload at a time, outside the test runner.
#include <co/stl.h>

int main() {
#ifdef COOST_DOCS_STD_QUEUE
    std::priority_queue<int> queue;
#else
    co::priority_queue<int> queue;
#endif
    queue.push(7);
    co::string text;
    text << queue;
    return text == "[7]" && queue.size() == 1 && queue.top() == 7 ? 0 : 1;
}
