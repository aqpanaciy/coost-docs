// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <cstring>

TEST_CASE("[contract][strings] append preserves bytes after an embedded zero") {
    co::string message("A");
    const char suffix[] = {'B', '\0', 'C'};
    message.append(suffix, sizeof suffix);
    const char expected[] = {'A', 'B', '\0', 'C'};
    REQUIRE(message.size() == sizeof expected);
    CHECK(std::memcmp(message.data(), expected, sizeof expected) == 0);
}
