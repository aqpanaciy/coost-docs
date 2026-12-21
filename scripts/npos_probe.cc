// SPDX-License-Identifier: MIT
// Build separately from the test runner so a link failure stays observable.
#include <co/string.h>

#ifdef COOST_DOCS_NPOS_ADDRESS
const size_t* address() {
    return &co::string::npos;
}
#endif

int main() {
#ifdef COOST_DOCS_NPOS_ADDRESS
    const size_t value = *address();
#else
    constexpr size_t value = co::string::npos;
#endif
    return value == static_cast<size_t>(-1) ? 0 : 1;
}
