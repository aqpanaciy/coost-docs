// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <vector>
#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--build-info") == 0) {
#if defined(__MINGW64__)
        std::printf("MinGW-w64 GCC %s", __VERSION__);
#elif defined(_MSC_VER)
        std::printf("MSVC %d.%d.%05d", _MSC_VER / 100, _MSC_VER % 100, _MSC_FULL_VER % 100000);
#elif defined(__linux__) && defined(__clang__)
        std::printf("Clang %d.%d.%d", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__linux__) && defined(__GNUC__)
        std::printf("GCC %d.%d.%d", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#else
        std::printf("C++");
#endif
        std::printf(" %s __cplusplus=%ld\n", DOCS_BUILD, static_cast<long>(__cplusplus));
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--runtime-info") == 0) {
        std::printf("bits=%zu", sizeof(void*) * 8);
#if defined(_MSC_VER)
#if defined(_DLL) && defined(_DEBUG)
        std::printf(" crt=MDd");
#elif defined(_DLL)
        std::printf(" crt=MD");
#else
        std::printf(" crt=static");
#endif
        std::printf(" iterators=%d", _ITERATOR_DEBUG_LEVEL);
#elif defined(__MINGW64__) || defined(__linux__)
#ifdef __MINGW64__
        std::printf(" crt=mingw");
#elif defined(__x86_64__) && defined(_GLIBCXX_RELEASE)
        std::printf(" x86_64 libstdc++=%d", _GLIBCXX_RELEASE);
#endif
#ifdef _GLIBCXX_ASSERTIONS
        std::printf(" checked-stl");
#endif
#ifdef __OPTIMIZE__
        std::printf(" optimized");
#endif
#endif
#ifdef _DEBUG
        std::printf(" _DEBUG");
#endif
#ifdef NDEBUG
        std::printf(" NDEBUG");
#endif
#ifdef __SANITIZE_ADDRESS__
        std::printf(" asan");
#endif
        std::puts("");
        return 0;
    }
    return doctest::Context(argc, argv).run();
}
