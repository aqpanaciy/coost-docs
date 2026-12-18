// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>

// Before d5254ea the two-way search split a mixed-case pattern before folding
// case and could skip a valid match. The lowercase reference finds it at 4.
TEST_CASE("[regression][strings] ifind handles mixed case in the pattern") {
    const co::string value("aaaabba");
    CHECK(value.ifind("Bba") == std::string("aaaabba").find("bba"));
}

TEST_CASE("[contract][strings] search positions and byte ranges") {
    const std::string bytes("ab\0cdab", 7);
    const co::string s(bytes);
    for (size_t pos = 0; pos <= bytes.size() + 1; ++pos) {
        CAPTURE(pos);
        CHECK(s.find("ab", pos) == bytes.find("ab", pos));
        CHECK(s.find('\0', pos) == bytes.find('\0', pos));
    }
    CHECK(s.find("\0c", 1, 2) == 2);
    CHECK(s.find('d', 1, 3) == std::string::npos);
    CHECK(s.find('d', 1, 4) == 4);
    CHECK(s.rfind("ab") == 5);
    CHECK(s.find("abc") == std::string::npos);
    CHECK(s.compare(bytes) == 0);
    CHECK(s.compare("ab") > 0);
    CHECK(s.compare("ab\0ce", 5) < 0);
}

TEST_CASE("[characterization][strings] empty needle at the end in 9f4986a") {
    const co::string s("abc");
    CHECK(s.find("", 1) == 1);
    CHECK(s.find("", s.size()) == std::string::npos);
}

TEST_CASE("[contract][strings] replacement limit and binary replacement") {
    co::string s("dev/api/dev");
    s.replace("dev", "prod", 1);
    CHECK(s == "prod/api/dev");
    CHECK(s.find("dev") == 9);
    s.replace("/", "::");
    CHECK(s == "prod::api::dev");
    s.replace("absent", "x");
    CHECK(s == "prod::api::dev");
    co::string packet("A\0B\0B", 5);
    packet.replace("\0B", 2, "!", 1);
    CHECK(packet == "A!!");
}
