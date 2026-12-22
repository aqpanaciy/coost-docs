// SPDX-License-Identifier: MIT
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    void* block = std::malloc(27);
    if (!block) return 3;
    *static_cast<volatile char*>(block) = 1;
    if (std::strcmp(argv[1], "clean") == 0) std::free(block);
    return 0;
}
