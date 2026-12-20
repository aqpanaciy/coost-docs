// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/json.h"
#include <cstdio>
#include <string>

TEST_CASE("[regression][json] string comparisons preserve bytes past zero") {
    json::any value;
    REQUIRE(value.parse_from(R"("A\u0000B")"));
    REQUIRE(value.is_string());
    REQUIRE(value.string_size() == 3);
    const std::string full("A\0B", 3);
    REQUIRE(value.as_string() == full);
    CHECK_FALSE(value == "A");
    CHECK(value != "A");
    for (const auto& candidate : {full, std::string("A"), std::string("A\0C", 3)}) {
        CAPTURE(candidate.size());
        const bool same = candidate == full;
        const co::string owned(candidate);
        CHECK((value == candidate) == same);
        CHECK((value != candidate) == !same);
        CHECK((value == owned) == same);
        CHECK((value != owned) == !same);
    }
}

TEST_CASE("[regression][json] serializers escape every ASCII control byte") {
    // Check the wire bytes first. A permissive parser can accept raw controls.
    for (int code = 0; code < 32; ++code) {
        CAPTURE(code);
        const std::string bytes = std::string("A") + char(code) + "B";
        const json::any value(bytes);
        char escape[7];
        std::snprintf(escape, sizeof escape, "\\u%04x", unsigned(code));
        const auto pos = std::string("\b\t\n\f\r").find(char(code));
        const std::string token = pos == std::string::npos
            ? std::string(escape) : std::string("\\") + "btnfr"[pos];
        const std::string expected = "\"A" + token + "B\"";
        CHECK(value.str() == expected);
        CHECK(value.pretty() == expected);
        CHECK(value.dbg() == expected);
        co::string output("data=");
        output << value;
        CHECK(output == "data=" + expected);
        json::any decoded;
        REQUIRE(decoded.parse_from(value.str()));
        CHECK(decoded.as_string() == bytes);
    }
}
