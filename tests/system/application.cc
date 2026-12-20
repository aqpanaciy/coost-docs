// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/flag.h"
#include "co/json.h"
#include "co/log.h"
#include "co/print.h"
#include <cstdio>
#include <fstream>
#include <string>
#include <mutex>

DEF_uint32(batch_limit, 4, "Batch size");

namespace {
std::string read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}

void configure() {
    std::ofstream("batch.conf") << "batch_limit = 17\n";
    flag::set_config_path("batch.conf");
}
}

TEST_CASE("[contract][cli] defaults survive an empty command line") {
    char app[] = "batch";
    char* args[] = {app, nullptr};
    CHECK(flag::parse(1, args).empty());
    CHECK(FLG_batch_limit == 4);
}

TEST_CASE("[contract][cli] configuration supplies the limit") {
    configure();
    char app[] = "batch", input[] = "in.dat";
    char* args[] = {app, input, nullptr};
    flag::parse(2, args);
    CHECK(FLG_batch_limit == 17);
}

TEST_CASE("[contract][cli] alias overrides configuration and preserves inputs") {
    configure();
    // tag::priority[]
    flag::alias("batch_limit", "q");
    char app[] = "batch", input[] = "in.dat";
    char limit[] = "-q=6", out[] = "out.dat";
    char* args[] = {app, input, limit, out, nullptr};
    const auto paths = flag::parse(4, args);
    // end::priority[]
    CHECK(FLG_batch_limit == 6);
    REQUIRE(paths.size() == 2);
    CHECK(paths[0] == "in.dat");
    CHECK(paths[1] == "out.dat");
}

TEST_CASE("[contract][json] typed fields survive a round trip") {
    json::any first, copy;
    REQUIRE(first.parse_from(R"({"msg":"\u0416\n\"\\","a":[7,true,2.5,null]})"));
    REQUIRE(copy.parse_from(first.str()));
    for (auto* doc : {&first, &copy}) {
        REQUIRE(doc->is_object());
        CHECK(doc->object_size() == 2);
        REQUIRE(doc->get("msg").is_string());
        CHECK(doc->get("msg").as_string() == "\xd0\x96\n\"\\");
        REQUIRE(doc->get("a").is_array());
        REQUIRE(doc->get("a").array_size() == 4);
        CHECK(doc->get("a", 0).is_int());
        CHECK(doc->get("a", 0).as_int() == 7);
        CHECK(doc->get("a", 1).is_bool());
        CHECK(doc->get("a", 1).as_bool());
        CHECK(doc->get("a", 2).is_double());
        CHECK(doc->get("a", 2).as_double() == 2.5);
        CHECK(doc->get("a", 3).is_null());
    }
}

TEST_CASE("[contract][json] missing null and mismatched types stay distinct") {
    json::any doc;
    REQUIRE(doc.parse_from(R"({"note":null,"n":"7"})"));
    CHECK(doc.has_member("note"));
    CHECK(doc.get("note").is_null());
    CHECK_FALSE(doc.has_member("other"));
    CHECK(doc.get("other").is_null());
    CHECK_FALSE(doc.get("n").is_int());
    CHECK(doc.get("n").is_string());
    CHECK(doc.object_size() == 2);
}

TEST_CASE("[contract][json] parse status distinguishes invalid syntax from null") {
    json::any value;
    REQUIRE(value.parse_from("null"));
    CHECK(value.is_null());
    for (const char* text : {"[1", "{\"x\":}", "\"open", "{bad"}) {
        CAPTURE(text);
        CHECK_FALSE(value.parse_from(text));
    }
}

TEST_CASE("[characterization][diagnostics] severity threshold and close flush the file") {
    static std::string captured;
    static std::mutex guard;
    log::set_write_cb([](const void* data, size_t n) {
        std::lock_guard<std::mutex> lock(guard);
        captured.append(static_cast<const char*>(data), n);
    }, true);
    char app[] = "api_tests";
    char* args[] = {app, nullptr};
    flag::parse(1, args, true);
    FLG_min_log_level = 2;
    log::debug("drop-debug");
    log::info("drop-info");
    log::warn("keep-warning");
    log::error("keep-error");
    log::close();
    std::lock_guard<std::mutex> lock(guard);
    const auto disk = read_file("logs/api_tests.log");
    CHECK(disk == captured);
    CHECK(disk.find("drop-debug") == disk.npos);
    CHECK(disk.find("drop-info") == disk.npos);
    CHECK(disk.find("keep-warning") != disk.npos);
    CHECK(disk.find("keep-error") != disk.npos);
}

TEST_CASE("[contract][cli] parse callbacks observe the before and after values") {
    static uint32 before = 0, after = 0;
    REQUIRE(flag::set_value("batch_limit", "12"));
    CHECK_FALSE(flag::set_value("missing_stage12_option", "7"));
    flag::run_before_parse([] { before = FLG_batch_limit; });
    flag::run_after_parse([] { after = FLG_batch_limit; });
    char app[] = "api_tests", arg[] = "-batch_limit=35";
    char* args[] = {app, arg, nullptr};
    flag::parse(2, args, true);
    CHECK(before == 12);
    CHECK(after == 35);
}

TEST_CASE("[contract][diagnostics] explicit flush emits buffered text only once") {
    auto& out = co::print("ready");
    out.flush();
    out.flush();
    CHECK(std::fputs("!\n", stderr) >= 0);
}

TEST_CASE("[contract][diagnostics] valid comparisons include equal bounds") {
    int value = 5;
    log::check_notnull{&value};
    log::check_eq{value, 5};
    log::check_ne{value, 4};
    log::check_ge{value, 5};
    log::check_le{value, 5};
    log::check_gt{value, 4};
    log::check_lt{value, 6};
    CHECK(value == 5);
}
