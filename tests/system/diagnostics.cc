// SPDX-License-Identifier: MIT
#include "../child.h"
#include "co/print.h"
#include <regex>

namespace {
void check_pair(const wchar_t* mode, const char* diagnostic) {
    const auto probe = L"system_probe.exe";
    REQUIRE(run_child(probe, (std::wstring(mode) + L" pass").c_str()) == 0);
    CHECK(contents("diagnostic.txt") == "completed\n");
    REQUIRE(std::filesystem::remove("diagnostic.txt"));

    REQUIRE(run_child(probe, (std::wstring(mode) + L" fail").c_str()) == fatal_status);
    const auto text = contents("diagnostic.txt");
    CHECK(text.find(diagnostic) != std::string::npos);
    CHECK(text.find("completed") == std::string::npos);
}
}

TEST_CASE("[characterization][diagnostics] fatal terminates before the next statement in dd7760f") {
    REQUIRE(run_child(L"system_probe.exe", L"fatal") == fatal_status);
    const auto text = contents("diagnostic.txt");
    CHECK(text.find("fatal error! probe-fatal-155") != std::string::npos);
    CHECK(text.find("unexpected return") == std::string::npos);
    CHECK(contents("logs/system_probe.fatal").find("fatal error! probe-fatal-155") != std::string::npos);
}

TEST_CASE("[characterization][diagnostics] check_notnull rejects a null pointer in dd7760f") {
    check_pair(L"notnull", "check_notnull failed! probe-pointer");
}

TEST_CASE("[characterization][diagnostics] check_eq rejects distinct values in dd7760f") {
    check_pair(L"eq", "check_eq failed: 5 vs 6! probe-eq");
}

TEST_CASE("[characterization][diagnostics] check_ne rejects equal values in dd7760f") {
    check_pair(L"ne", "check_ne failed: 5 vs 5! probe-ne");
}

TEST_CASE("[characterization][diagnostics] check_lt rejects equality in dd7760f") {
    check_pair(L"lt", "check_lt failed: 5 vs 5! probe-lt");
}

TEST_CASE("[characterization][diagnostics] check_le accepts equality in dd7760f") {
    check_pair(L"le", "check_le failed: 5 vs 4! probe-le");
}

TEST_CASE("[characterization][diagnostics] check_gt rejects equality in dd7760f") {
    check_pair(L"gt", "check_gt failed: 5 vs 5! probe-gt");
}

TEST_CASE("[characterization][diagnostics] check_ge accepts equality in dd7760f") {
    check_pair(L"ge", "check_ge failed: 5 vs 6! probe-ge");
}

TEST_CASE("[characterization][diagnostics] style tags preserve ordered text in dd7760f") {
    using c = co::color;
    const auto verify = [](auto token, const char* text, int style) {
        REQUIRE(token.s != nullptr);
        CHECK(std::string(token.s) == text);
        CHECK(token.c == style);
    };
    verify(c::deflt("job"), "job", 0);
    verify(c::red("failed"), "failed", 1);
    verify(c::green("ok"), "ok", 2);
    verify(c::yellow("retry"), "retry", 3);
    verify(c::blue("queued"), "queued", 4);
    verify(c::magenta("hold"), "hold", 5);
    verify(c::cyan("idle"), "idle", 6);
    verify(c::bold("done"), "done", 8);

    REQUIRE(run_child(L"palette_example.exe") == 0);
    const auto plain = std::regex_replace(contents("diagnostic.txt"), std::regex("\x1b\\[[0-9;]*m"), "");
    CHECK(plain == "job failed ok retry queued hold idle done\n");
}

TEST_CASE("[characterization][diagnostics] bright tags borrow text and preserve style in da8f57a") {
    using c = co::color;
    const auto styles = {c::bright_red, c::bright_green, c::bright_yellow,
                         c::bright_blue, c::bright_magenta, c::bright_cyan};
    char text[] = "status";
    for (int repeat = 0; repeat < 2; ++repeat) {
        int expected = 9;
        for (auto style : styles) {
            const auto token = style(text);
            CHECK(static_cast<const void*>(token.s) == static_cast<const void*>(text));
            CHECK(token.c == expected);
            CHECK(std::string(text, sizeof(text)) == std::string("status\0", 7));
            ++expected;
        }
    }
}

TEST_CASE("[characterization][diagnostics] bright output to a file is plain in da8f57a") {
    REQUIRE(run_child(L"bright_example.exe") == 0);
    CHECK(contents("diagnostic.txt") == "RGYBMC\nRGYBMC\n");
}
