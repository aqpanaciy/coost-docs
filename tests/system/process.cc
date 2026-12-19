// SPDX-License-Identifier: MIT
#include "../child.h"

TEST_CASE("[characterization][cli] invalid number stops parsing") {
    CHECK(run_child(L"system_probe.exe", L"invalid") == 0);
    CHECK(contents("diagnostic.txt") == "invalid value: wrong-number\n");
}

TEST_CASE("[characterization][diagnostics] assert reports the failed condition") {
    CHECK(run_child(L"system_probe.exe", L"assert") == DWORD(-1));
    CHECK(contents("diagnostic.txt").find("runtime_assert(false) failed! assert-marker") != std::string::npos);
    CHECK(contents("logs/system_probe.fatal").find("runtime_assert failed") != std::string::npos);
}

TEST_CASE("[characterization][diagnostics] check records the supplied message") {
    CHECK(run_child(L"system_probe.exe", L"check") == DWORD(-1));
    for (auto* file : {"diagnostic.txt", "logs/system_probe.fatal", "logs/system_probe.log"}) {
        CHECK(contents(file).find("check failed! check-marker") != std::string::npos);
    }
}
