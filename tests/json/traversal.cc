// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/json.h"
#include <initializer_list>
#include <map>
#include <string>

namespace {
void check_array(const json::any& items, std::initializer_list<int> expected) {
    REQUIRE(items.is_array());
    REQUIRE(items.array_size() == expected.size());
    uint32 i = 0;
    for (int value : expected) {
        CHECK(items.get(i) == value);
        ++i;
    }
}

void check_fields(const json::any& doc) {
    REQUIRE(doc.is_object());
    CHECK(doc.object_size() == 2);
    CHECK_FALSE(doc.has_member("drop"));
    CHECK(doc.get("id") == 7);
    CHECK(doc.get("row", "name") == "blue");
}

void check_empty_range(const json::any& value) {
    CAPTURE(value.type());
    auto it = value.begin();
    CHECK(it == value.end());
    CHECK_FALSE(it != value.end());
}
}

TEST_CASE("[contract][json] remove fills an array gap while erase preserves order") {
    auto fast = json::array({1, 2, 3, 4});
    auto stable = json::array({1, 2, 3, 4});
    fast.remove(uint32(0));
    stable.erase(uint32(0));
    check_array(fast, {4, 2, 3});
    check_array(stable, {2, 3, 4});

    fast.remove(uint32(3));
    stable.erase(uint32(3));
    check_array(fast, {4, 2, 3});
    check_array(stable, {2, 3, 4});

    fast.remove(uint32(2));
    stable.erase(uint32(2));
    check_array(fast, {4, 2});
    check_array(stable, {2, 3});
}

TEST_CASE("[contract][json] deleting a key preserves unrelated fields") {
    const char* text = R"({"id":7,"drop":[1,2],"row":{"name":"blue"}})";
    auto fast = json::parse(text);
    auto stable = json::parse(text);
    REQUIRE(fast.has_member("drop"));
    REQUIRE(stable.has_member("drop"));
    fast.remove("drop");
    stable.erase("drop");
    check_fields(fast);
    check_fields(stable);
    fast.remove("absent");
    stable.erase("absent");
    check_fields(fast);
    check_fields(stable);
}

TEST_CASE("[contract][json] array iteration follows index order up to the end marker") {
    const auto items = json::array({8, 3, 8, 1});
    auto it = items.begin();
    for (int expected : {8, 3, 8, 1}) {
        REQUIRE(it != items.end());
        REQUIRE_FALSE(it == items.end());
        CHECK(*it == expected);
        ++it;
    }
    CHECK(it == items.end());
    CHECK_FALSE(it != items.end());
}

TEST_CASE("[contract][json] object iteration visits each key and value exactly once") {
    const auto doc = json::object({{"red", 5}, {"blue", 2}, {"green", 9}});
    std::map<std::string, int> remaining{{"blue", 2}, {"green", 9}, {"red", 5}};
    auto it = doc.begin();
    while (!remaining.empty()) {
        REQUIRE(it != doc.end());
        REQUIRE_FALSE(it == doc.end());
        REQUIRE(it.key() != nullptr);
        auto field = remaining.find(it.key());
        REQUIRE(field != remaining.end());
        CHECK(it.value() == field->second);
        remaining.erase(field);
        ++it;
    }
    CHECK(it == doc.end());
    CHECK_FALSE(it != doc.end());
}

TEST_CASE("[contract][json] scalars and empty containers start at the end marker") {
    check_empty_range(json::any());
    check_empty_range(json::any(true));
    check_empty_range(json::any(7));
    check_empty_range(json::any(1.25));
    check_empty_range(json::any("text"));
    check_empty_range(json::array());
    check_empty_range(json::object());

    auto items = json::array({1});
    items.erase(uint32(0));
    check_empty_range(items);
    auto doc = json::object({{"id", 1}});
    doc.remove("id");
    check_empty_range(doc);
}
