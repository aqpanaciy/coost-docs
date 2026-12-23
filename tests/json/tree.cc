// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/json.h"
#include <limits>
#include <utility>

namespace {
void check_shape(const json::any& value, int tag, uint32 size) {
    CAPTURE(tag);
    CHECK(value.type() == tag);
    CHECK(value.size() == size);
    CHECK(value.empty() == (size == 0));
}

void check_record(const json::any& value, int id) {
    REQUIRE(value.is_object());
    CHECK(value.object_size() == 1);
    REQUIRE(value.get("ids").is_array());
    CHECK(value.get("ids").array_size() == 1);
    CHECK(value.get("ids", 0) == id);
}
}

TEST_CASE("[contract][json] type tags distinguish values with the same size") {
    using json::any;
    check_shape(any(), any::t_null, 0);
    check_shape(any(nullptr), any::t_null, 0);
    check_shape(any(false), any::t_bool, 0);
    check_shape(any(7), any::t_int, 0);
    check_shape(any(1.25), any::t_double, 0);
    check_shape(any(""), any::t_string, 0);
    check_shape(any("A\0B", 3), any::t_string, 3);
    check_shape(json::array(), any::t_array, 0);
    check_shape(json::array({1, 2}), any::t_array, 2);
    check_shape(json::object(), any::t_object, 0);
    check_shape(json::object({{"key", nullptr}}), any::t_object, 1);
}

TEST_CASE("[contract][json] numeric constructors preserve representable values") {
    const json::any flag(true), fraction(1.25);
    REQUIRE(flag.type() == json::any::t_bool);
    CHECK(flag.as_bool());
    REQUIRE(fraction.type() == json::any::t_double);
    CHECK(fraction.as_double() == 1.25);
    const json::any negative(int64(-4294967297LL));
    const json::any maximum((std::numeric_limits<uint32>::max)());
    const json::any wide(uint64(4294967297ULL));
    REQUIRE(negative.type() == json::any::t_int);
    REQUIRE(maximum.type() == json::any::t_int);
    REQUIRE(wide.type() == json::any::t_int);
    CHECK(negative.as_int64() == -4294967297LL);
    CHECK(maximum.as_int64() == 4294967295LL);
    CHECK(wide.as_int64() == 4294967297LL);
}

TEST_CASE("[contract][json] int32 conversion accepts numbers text and flags") {
    CHECK(json::any(int64(-2147483648LL)).as_int32() == -2147483647 - 1);
    CHECK(json::any(uint32(2147483647)).as_int32() == 2147483647);
    CHECK(json::any(-1.75).as_int32() == -1);
    CHECK(json::any("42").as_int32() == 42);
    CHECK(json::any(true).as_int32() == 1);
    CHECK(json::any(false).as_int32() == 0);
    CHECK(json::any(nullptr).as_int32() == 0);
}

#ifdef _WIN32
TEST_CASE("[characterization][json] maximum uint64 uses signed storage on Windows") {
#else
TEST_CASE("[characterization][json] maximum uint64 uses signed storage on Linux") {
#endif
    const json::any value((std::numeric_limits<uint64>::max)());
    REQUIRE(value.type() == json::any::t_int);
    CHECK(value.as_int64() == -1);
    CHECK(value.str() == "-1");
}

TEST_CASE("[contract][json] explicit arrays retain key value pairs in order") {
    const auto empty_array = json::array();
    const auto empty_object = json::object();
    CHECK(empty_array.is_array());
    CHECK(empty_array.empty());
    CHECK(empty_object.is_object());
    CHECK(empty_object.empty());

    const json::any inferred{{"id", 7}, {"items", {4, 2}}};
    const auto object = json::object({{"id", 7}, {"items", json::array({4, 2})}});
    for (const auto* doc : {&inferred, &object}) {
        REQUIRE(doc->is_object());
        CHECK(doc->object_size() == 2);
        CHECK(doc->get("id") == 7);
        CHECK(doc->get("items", 0) == 4);
        CHECK(doc->get("items", 1) == 2);
    }
    const auto pairs = json::array({{"id", 7}, {"items", {4, 2}}});
    REQUIRE(pairs.is_array());
    CHECK(pairs.array_size() == 2);
    CHECK(pairs.get(0, 0) == "id");
    CHECK(pairs.get(0, 1) == 7);
    CHECK(pairs.get(1, 0) == "items");
    CHECK(pairs.get(1, 1, 0) == 4);
    CHECK(pairs.get(1, 1, 1) == 2);
}

TEST_CASE("[contract][json] construction and assignment transfer nested trees") {
    auto from_lvalue = [] {
        auto source = json::parse(R"({"ids":[7]})");
        json::any result(source);
        CHECK(source.is_null());
        return result;
    }();
    auto from_rvalue = [] {
        auto source = json::parse(R"({"ids":[8]})");
        json::any result(std::move(source));
        CHECK(source.is_null());
        return result;
    }();
    check_record(from_lvalue, 7);
    check_record(from_rvalue, 8);
    {
        auto first = json::parse(R"({"ids":[9]})");
        auto second = json::parse(R"({"ids":[10]})");
        from_lvalue = first;
        from_rvalue = std::move(second);
        CHECK(first.is_null());
        CHECK(second.is_null());
    }
    check_record(from_lvalue, 9);
    check_record(from_rvalue, 10);
}

TEST_CASE("[contract][json] both swap overloads exchange owners before repeated reset") {
    auto record = json::parse(R"({"ids":[3]})");
    auto list = json::array({5});
    record.swap(list);
    CHECK(record.get(0) == 5);
    check_record(list, 3);
    record.swap(std::move(list));
    check_record(record, 3);
    CHECK(list.get(0) == 5);
    record.reset();
    CHECK(record.is_null());
    record.reset();
    CHECK(record.is_null());
    CHECK(list.get(0) == 5);
}

TEST_CASE("[contract][json] signed and unsigned reads leave arrays unchanged") {
    auto items = json::array({7, 9});
    const auto& view = items;
    CHECK(&items.get() == &items);
    CHECK(&view.get() == &view);
    CHECK(items.get(uint32(1)) == 9);
    CHECK(view.get(0) == 7);
    CHECK(items[0] == 7);
    CHECK(items[uint32(1)] == 9);
    CHECK(view[1] == 9);
    CHECK(view[uint32(0)] == 7);
    CHECK(items.get(-1).is_null());
    CHECK(view.get(uint32(2)).is_null());
    CHECK(items[-1].is_null());
    CHECK(items[uint32(2)].is_null());
    CHECK(view[-1].is_null());
    CHECK(view[uint32(2)].is_null());
    CHECK(items.size() == 2);
    CHECK(items.get(0) == 7);
    CHECK(items.get(1) == 9);
}

TEST_CASE("[contract][json] const lookup distinguishes missing keys from null by membership") {
    const auto doc = json::parse(R"({"note":null,"id":5})");
    REQUIRE(doc.object_size() == 2);
    CHECK(doc["id"] == 5);
    CHECK(doc["note"].is_null());
    CHECK(doc["missing"].is_null());
    CHECK(doc.has_member("note"));
    CHECK_FALSE(doc.has_member("missing"));
    CHECK(doc.object_size() == 2);
}

TEST_CASE("[contract][json] set replaces the root and fills gaps without losing siblings") {
    auto doc = json::object({{"old", 1}});
    CHECK(&doc.set(42) == &doc);
    CHECK(doc == 42);
    doc.set(nullptr);
    REQUIRE(doc.is_null());
    CHECK(doc.set("row", "ids", 2, 7) == 7);
    REQUIRE(doc.get("row", "ids").array_size() == 3);
    CHECK(doc.get("row", "ids", 0).is_null());
    CHECK(doc.get("row", "ids", 1).is_null());
    CHECK(doc.get("row", "ids", 2) == 7);
    doc.set("name", "batch");
    doc.set("row", "ok", true);
    doc.set("row", "ids", 0, 4);
    doc.set("row", "ids", 2, 9);
    CHECK(doc.object_size() == 2);
    CHECK(doc.get("name") == "batch");
    CHECK(doc.get("row", "ok") == true);
    CHECK(doc.get("row", "ids").array_size() == 3);
    CHECK(doc.get("row", "ids", 0) == 4);
    CHECK(doc.get("row", "ids", 1).is_null());
    CHECK(doc.get("row", "ids", 2) == 9);
}

TEST_CASE("[contract][json] insertion replaces scalars and transfers nested values") {
    json::any list(42), object(false);
    {
        auto first = json::parse(R"({"ids":[3]})");
        auto second = json::parse(R"({"ids":[4]})");
        list.push_back(std::move(first));
        object.add_member("record", second);
        CHECK(first.is_null());
        CHECK(second.is_null());
    }
    REQUIRE(list.is_array());
    REQUIRE(object.is_object());
    list.push_back(8);
    object.add_member("count", 2);
    CHECK(list.array_size() == 2);
    CHECK(object.object_size() == 2);
    check_record(list.get(0), 3);
    check_record(object.get("record"), 4);
    CHECK(list.get(1) == 8);
    CHECK(object.get("count") == 2);
}
