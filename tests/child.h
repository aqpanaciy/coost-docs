// SPDX-License-Identifier: MIT
#pragma once
#include <doctest/doctest.h>
#include "co/defer.h"
#include <filesystem>
#include <fstream>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <chrono>
#include <csignal>
#include <fcntl.h>
#include <sstream>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>
#endif

namespace {
std::string contents(const char* name) {
    std::ifstream f(name);
    return {std::istreambuf_iterator<char>(f), {}};
}

// Each launch requires a fresh capture file in the isolated case directory.
#ifdef _WIN32
constexpr DWORD fatal_status = DWORD(-1);
DWORD run_child(const wchar_t* binary, const wchar_t* mode = L"") {
    wchar_t path[32768];
    const auto n = GetModuleFileNameW(nullptr, path, 32768);
    REQUIRE(n > 0);
    REQUIRE(n < 32768);
    auto exe = std::filesystem::path(path).parent_path() / binary;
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
#else
constexpr int fatal_status = -SIGABRT;

// The fixture arguments are space-separated ASCII tokens, never shell commands.
int run_child(const wchar_t* binary, const wchar_t* mode = L"") {
    const auto exe = std::filesystem::read_symlink("/proc/self/exe").parent_path()
                   / std::filesystem::path(binary).stem();
    REQUIRE(std::filesystem::is_regular_file(exe));
    REQUIRE(::access(exe.c_str(), X_OK) == 0);
    std::vector<std::string> tokens{exe.string()};
    std::wistringstream args(mode);
    for (std::wstring token; args >> token;) tokens.emplace_back(token.begin(), token.end());
    std::vector<char*> argv;
    for (auto& token : tokens) argv.push_back(token.data());
    argv.push_back(nullptr);
    const int file = ::open("diagnostic.txt", O_WRONLY | O_CREAT | O_EXCL, 0600);
    REQUIRE(file >= 0);
    defer(::close(file));
    const pid_t child = ::fork();
    if (child == 0) {
        if (::dup2(file, STDOUT_FILENO) < 0 || ::dup2(file, STDERR_FILENO) < 0) _exit(126);
        ::close(file);
        ::execv(exe.c_str(), argv.data());
        _exit(127);
    }
    REQUIRE(child > 0);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(7);
    int status = 0;
    for (;;) {
        const auto result = ::waitpid(child, &status, WNOHANG);
        if (result == child) break;
        if (result < 0 && errno != EINTR) FAIL("waitpid failed");
        if (std::chrono::steady_clock::now() >= deadline) {
            ::kill(child, SIGKILL);
            while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {}
            FAIL("Child failed to finish within the deadline");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE((WIFEXITED(status) || WIFSIGNALED(status)));
    return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
}
#endif
}
