// SPDX-License-Identifier: MIT
#include "../child.h"
#include "co/flag.h"

DEC_bool(sync_enabled);
DEC_int32(sync_offset);
DEC_int64(sync_epoch);
DEC_uint32(sync_batch);
DEC_uint64(sync_total);
DEC_double(sync_ratio);
// tag::declaration[]
DEC_string(sync_label);
// end::declaration[]

TEST_CASE("[contract][cli] version and flag visibility agree across help and generated config") {
    const auto probe = L"system_probe.exe";
    REQUIRE(run_child(probe, L"shown --version") == 0);
    CHECK(contents("diagnostic.txt") == "probe-15.5\n");
    for (const auto* mode : {L"shown", L"hidden", L"restored"}) {
        const bool visible = std::wstring(mode) != L"hidden";
        REQUIRE(std::filesystem::remove("diagnostic.txt"));
        REQUIRE(run_child(probe, (std::wstring(mode) + L" --help").c_str()) == 0);
        const auto help = contents("diagnostic.txt");
        CHECK(help.find("-probe_public") != std::string::npos);
        CHECK((help.find("-probe_limit") != std::string::npos) == visible);

        REQUIRE(std::filesystem::remove("diagnostic.txt"));
        REQUIRE(run_child(probe, (std::wstring(mode) + L" -mkconf").c_str()) == 0);
        const auto config = contents("probe.conf");
        CHECK(config.find("\nprobe_public = 19\n") != std::string::npos);
        CHECK((config.find("\nprobe_limit = 4\n") != std::string::npos) == visible);
        CHECK((config.find("probe_limit") != std::string::npos) == visible);
        REQUIRE(std::filesystem::remove("probe.conf"));
    }
}

TEST_CASE("[contract][cli] seven declarations share defaults and overrides across translation units") {
    CHECK(FLG_sync_enabled);
    CHECK(FLG_sync_offset == 3);
    CHECK(FLG_sync_epoch == 7);
    CHECK(FLG_sync_batch == 8);
    CHECK(FLG_sync_total == 12);
    CHECK(FLG_sync_ratio == 0.5);
    CHECK(FLG_sync_label == "night shift");

    char app[] = "sync", enabled[] = "--sync_enabled=false", offset[] = "--sync_offset=-12";
    char epoch[] = "--sync_epoch=-5000000000", batch[] = "--sync_batch=4000000000";
    char total[] = "--sync_total=10000000000000000000", ratio[] = "--sync_ratio=0.125";
    char label[] = "--sync_label=day shift";
    char* args[] = {app, enabled, offset, epoch, batch, total, ratio, label, nullptr};
    REQUIRE(flag::parse(8, args, true).empty());
    CHECK_FALSE(FLG_sync_enabled);
    CHECK(FLG_sync_offset == -12);
    CHECK(FLG_sync_epoch == -5000000000LL);
    CHECK(FLG_sync_batch == 4000000000u);
    CHECK(FLG_sync_total == 10000000000000000000ULL);
    CHECK(FLG_sync_ratio == 0.125);
    CHECK(FLG_sync_label == "day shift");
}
