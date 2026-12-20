// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include <string>
#include <type_traits>
#include <vector>
#include "records.h"

TEST_CASE("[contract][generated] standard fields preserve nested values and wide integers") {
    audit::Record item{};
    static_assert(std::is_same_v<decltype(item.label), std::string>);
    static_assert(std::is_same_v<decltype(item.tags), std::vector<std::string>>);
    json::any doc;
    REQUIRE(doc.parse_from(R"({"label":"order","count":9,"serial":4294967297,"ratio":1.25,
                              "tags":["x","y"],"child":{"live":true}})"));
    item.from_json(doc);
    CHECK(item.label == "order");
    CHECK(item.count == 9);
    CHECK(item.serial == 4294967297LL);
    CHECK(item.ratio == 1.25);
    CHECK(item.child.live);
    REQUIRE(item.tags.size() == 2);
    CHECK(item.tags[0] == "x");
    CHECK(item.tags[1] == "y");
    const auto back = item.as_json();
    CHECK(back.get("serial").as_int64() == 4294967297LL);
    CHECK(back.get("child", "live").as_bool());
    CHECK(back.get("tags", 1) == "y");
}

TEST_CASE("[characterization][generated] absent fields and repeated decoding need caller policy") {
    audit::Record item{};
    CHECK(item.count == 0);
    item.from_json(json::parse(R"({"tags":["x"]})"));
    CHECK(item.count == 0);
    item.from_json(json::parse(R"({"tags":["y"]})"));
    REQUIRE(item.tags.size() == 2);
    CHECK(item.tags[0] == "x");
    CHECK(item.tags[1] == "y");
    audit::Record fresh{};
    fresh.from_json(json::parse(R"({"tags":["y"]})"));
    REQUIRE(fresh.tags.size() == 1);
    CHECK(fresh.tags[0] == "y");
}
