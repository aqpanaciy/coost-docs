// SPDX-License-Identifier: MIT
// Negative control for the isolated ASan job only.
#include <cstdlib>
#include <cstdio>

#ifndef __SANITIZE_ADDRESS__
#error This control must be instrumented
#endif

int main() {
    volatile size_t index = 8;
    volatile char* bytes = static_cast<char*>(std::malloc(8));
    if (!bytes) return 2;
    std::fputs("asan_probe: one byte beyond malloc\n", stderr);
    std::fflush(stderr);
    bytes[index] = 'x';
    std::free(const_cast<char*>(bytes));
    return 0;
}
