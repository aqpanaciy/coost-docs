// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/defer.h"
#include <filesystem>
#include <fstream>
#include <string>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {
std::string contents(const char* name) {
    std::ifstream f(name);
    return {std::istreambuf_iterator<char>(f), {}};
}

// Keep the crash handler of the library separate from doctest's handler.
DWORD probe(const wchar_t* mode) {
    wchar_t path[32768];
    const auto n = GetModuleFileNameW(nullptr, path, 32768);
    REQUIRE(n > 0);
    REQUIRE(n < 32768);
    auto exe = std::filesystem::path(path).parent_path() / L"system_probe.exe";
    std::wstring args = L"\"" + exe.wstring() + L"\" " + mode;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE file = CreateFileW(L"diagnostic.txt", GENERIC_WRITE, FILE_SHARE_READ,
                              &sa, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(file != INVALID_HANDLE_VALUE);
    defer(CloseHandle(file));
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdOutput = start.hStdError = file;
    start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process{};
    REQUIRE(CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, TRUE,
                           CREATE_NO_WINDOW, nullptr, nullptr, &start, &process));
    CloseHandle(process.hThread);
    defer(CloseHandle(process.hProcess));
    const auto status = WaitForSingleObject(process.hProcess, 7000);
    if (status != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 124);
        WaitForSingleObject(process.hProcess, 1000);
        FAIL("Child failed to finish within the deadline");
    }
    DWORD code = 0;
    REQUIRE(GetExitCodeProcess(process.hProcess, &code));
    return code;
}
}

TEST_CASE("[characterization][cli] invalid number stops parsing") {
    CHECK(probe(L"invalid") == 0);
    CHECK(contents("diagnostic.txt") == "invalid value: wrong-number\n");
}

TEST_CASE("[characterization][diagnostics] assert reports the failed condition") {
    CHECK(probe(L"assert") == DWORD(-1));
    CHECK(contents("diagnostic.txt").find("runtime_assert(false) failed! assert-marker") != std::string::npos);
    CHECK(contents("logs/system_probe.fatal").find("runtime_assert failed") != std::string::npos);
}

TEST_CASE("[characterization][diagnostics] check records the supplied message") {
    CHECK(probe(L"check") == DWORD(-1));
    for (auto* file : {"diagnostic.txt", "logs/system_probe.fatal", "logs/system_probe.log"}) {
        CHECK(contents(file).find("check failed! check-marker") != std::string::npos);
    }
}
