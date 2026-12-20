// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--build-info") == 0) {
#if defined(__MINGW64__)
        std::printf("MinGW-w64 GCC %s", __VERSION__);
#elif defined(_MSC_VER)
        std::printf("MSVC %d.%d.%05d", _MSC_VER / 100, _MSC_VER % 100, _MSC_FULL_VER % 100000);
#else
        std::printf("C++");
#endif
        std::printf(" %s __cplusplus=%ld\n", DOCS_BUILD, static_cast<long>(__cplusplus));
        return 0;
    }
    return doctest::Context(argc, argv).run();
}
