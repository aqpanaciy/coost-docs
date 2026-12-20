// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/base64.h"
#include "co/json.h"
#include <string>

TEST_CASE("[contract][json] nested input respects the supplied byte range") {
    const std::string doc = R"({"rows":[{"v":[null,{"id":37}]}]})";
    const auto extra = doc + "!";
    json::any tree;
    REQUIRE(tree.parse_from(extra.data(), doc.size()));
    const auto& id = tree.get("rows", 0, "v", 1, "id");
    REQUIRE(id.is_int());
    CHECK(id.as_int() == 37);
    CHECK(tree.get("rows", 0, "v", 0).is_null());
    CHECK(tree.get("rows", 1, "v").is_null());
    for (size_t n = 1; n < doc.size(); ++n) {
        CAPTURE(n);
        CHECK_FALSE(tree.parse_from(doc.data(), n));
    }
    CHECK_FALSE(tree.parse_from(extra));
    CHECK_FALSE(tree.parse_from(co::string(R"({"rows":[{"v":[1}}]})")));
    REQUIRE(tree.parse_from(doc));
    CHECK(tree.get("rows", 0, "v", 1, "id") == 37);
}

TEST_CASE("[contract][encoding] empty input and bad blocks share the empty result") {
    const std::string empty;
    CHECK(co::base64_decode(empty).empty());
    for (const std::string bad : {"!", "!AAA", "Zg=A", "Zg=", "====", "AA!A"}) {
        CAPTURE(bad);
        CHECK(co::base64_decode(bad).empty());
        CHECK(co::base64_decode(co::string(bad)).empty());
    }
    const std::string raw("A\0B", 3);
    CHECK(co::base64_encode(raw) == "QQBC");
    CHECK(co::base64_encode(co::string(raw)) == "QQBC");
    CHECK(co::base64_decode("QQBC!", 4) == raw);
    CHECK(co::base64_decode("QQBC!", 5).empty());
}

TEST_CASE("[contract][json] deep copy outlives the source and preserves array order") {
    json::any copy;
    {
        json::any original;
        REQUIRE(original.parse_from(R"({"v":[1,2,3,4]})"));
        copy = original.dup();
        original["v"].remove(0);
        CHECK(original.get("v", 0) == 4);
        CHECK(copy.get("v", 0) == 1);
    }
    auto& array = copy["v"];
    array.erase(0);
    array.erase(99);
    REQUIRE(array.array_size() == 3);
    for (int i = 0; i < 3; ++i) CHECK(array.get(i) == i + 2);
    json::any item(5);
    array.push_back(item);
    CHECK(item.is_null());
    CHECK(array.get(3) == 5);
}
