// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/json.h"
#include <string>

namespace {
void check_fields(const json::any& doc) {
    const auto& text = doc.get("row", 0);
    REQUIRE(text.is_string());
    CHECK(text.as_string() == std::string("A\0B", 3));
    const auto& number = doc.get("row", 1);
    REQUIRE(number.is_int());
    CHECK(number.as_int() == -7);
}

void check_bytes(const json::any& value, size_t count) {
    REQUIRE(value.is_string());
    REQUIRE(value.string_size() == count);
    const char* data = value.as_c_str();
    REQUIRE(data != nullptr);
    CHECK(std::string(data, count) == std::string("A\0B", count));
    CHECK(data[count] == '\0');
}

template<class T>
void check_match(const json::any& value, T same, T different) {
    CHECK(value == same);
    CHECK_FALSE(value != same);
    CHECK_FALSE(value == different);
    CHECK(value != different);
    const json::any missing;
    CHECK_FALSE(missing == same);
    CHECK(missing != same);
}

void check_rendered(const co::string& text) {
    const std::string wire(text.data(), text.size());
    CHECK(wire.find(R"("A\u0000B")") != std::string::npos);
    CHECK(wire.find('\0') == std::string::npos);
    json::any decoded;
    REQUIRE(decoded.parse_from(text));
    check_fields(decoded);
}
}

TEST_CASE("[contract][json] parse respects the document boundary and reports null") {
    const std::string doc = R"({"row":["A\u0000B",-7]})";
    const std::string extra = doc + "!";
    const std::string cut = doc.substr(0, doc.size() - 1);
    check_fields(json::parse(extra.data(), doc.size()));
    check_fields(json::parse(doc));
    check_fields(json::parse(co::string(doc)));
    CHECK(json::parse(extra.data(), extra.size()).is_null());
    CHECK(json::parse(cut.data(), cut.size()).is_null());
    for (const auto& invalid : {extra, cut, doc + std::string("\0!", 2)}) {
        CHECK(json::parse(invalid).is_null());
        CHECK(json::parse(co::string(invalid)).is_null());
        json::any rejected;
        CHECK_FALSE(rejected.parse_from(invalid.data(), invalid.size()));
    }
    CHECK(json::parse("null", 4).is_null());
    json::any result;
    REQUIRE(result.parse_from("null", 4));
    CHECK(result.is_null());
}

TEST_CASE("[contract][json] counted and terminated strings own their bytes") {
    json::any counted, terminated, standard, owned;
    {
        std::string source("A\0B", 3);
        co::string copy(source);
        counted = json::any(source.data(), source.size());
        terminated = json::any(source.c_str());
        standard = json::any(source);
        owned = json::any(copy);
        source[0] = copy[0] = 'X';
        source[2] = copy[2] = 'Y';
    }
    check_bytes(counted, 3);
    check_bytes(terminated, 1);
    check_bytes(standard, 3);
    check_bytes(owned, 3);
    const json::any number(7);
    CHECK(number.string_size() == 0);
    REQUIRE(number.as_c_str() != nullptr);
    CHECK(number.as_c_str()[0] == '\0');
}

TEST_CASE("[contract][json] scalar comparisons require matching types and values") {
    const json::any flag(true), integer(1), real(1.0);
    check_match(flag, true, false);
    check_match(integer, 1, 2);
    check_match(real, 1.0, 1.5);
    check_match(json::any("one"), "one", "two");
    check_match(json::any("one"), std::string("one"), std::string("two"));
    check_match(json::any("one"), co::string("one"), co::string("two"));
    CHECK_FALSE(flag == 1);
    CHECK_FALSE(flag == 1.0);
    CHECK_FALSE(integer == true);
    CHECK_FALSE(integer == 1.0);
    CHECK_FALSE(real == true);
    CHECK_FALSE(real == 1);
    CHECK(flag != 1);
    CHECK(flag != 1.0);
    CHECK(integer != true);
    CHECK(integer != 1.0);
    CHECK(real != true);
    CHECK(real != 1);
    check_match(json::parse("-4294967297"), int64(-4294967297LL), int64(-1));
    check_match(json::parse("4294967295"), uint32(4294967295U), uint32(0));
    check_match(json::parse("4294967297"), uint64(4294967297ULL), uint64(1));
}

TEST_CASE("[contract][json] pretty and stream output preserve nested data") {
    const auto doc = json::parse(R"({"row":["A\u0000B",-7]})");
    REQUIRE(doc.is_object());
    check_rendered(doc.pretty());
    co::string stream("data=");
    co::string& appended = stream << doc;
    CHECK(&appended == &stream);
    REQUIRE(stream.size() > 5);
    CHECK(std::string(stream.data(), 5) == "data=");
    check_rendered(co::string(stream.data() + 5, stream.size() - 5));
}

TEST_CASE("[characterization][json] decimal limits apply to nested values") {
    const auto doc = json::parse("[1.239]");
    REQUIRE(doc.is_array());
    CHECK(doc.str(2) == "[1.23]");
    CHECK(doc.dbg(2) == "[1.23]");
    CHECK(doc.str(3) == "[1.239]");
    const auto decoded = json::parse(doc.pretty(2));
    REQUIRE(decoded.get(0).is_double());
    CHECK(decoded.get(0).as_double() == doctest::Approx(1.23));
}

TEST_CASE("[characterization][json] debug strings shorten above 512 bytes") {
    const std::string prefix = "0123456789abcdef0123456789ABCDEF";
    const std::string limit = prefix + std::string(480, 'x');
    CHECK(json::any(limit).dbg() == "\"" + limit + "\"");
    const json::any longer(limit + "y");
    CHECK(longer.dbg() == "\"" + prefix + "...\"");
    CHECK(longer.str() == "\"" + limit + "y\"");
    CHECK(longer.pretty() == "\"" + limit + "y\"");
}
