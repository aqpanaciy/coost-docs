// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <cmath>
#include <limits>
#include <string>

namespace {
std::string render(double value, int places = 324) {
    char buffer[32];
    const int n = co::dtoa(value, buffer, places);
    REQUIRE(n > 0);
    REQUIRE(static_cast<size_t>(n) <= sizeof buffer);
    return std::string(buffer, n);
}
}

TEST_CASE("[characterization][strings] dtoa spelling in 9f4986a") {
    CHECK(render(0.0) == "0.0");
    CHECK(render(-3.125) == "-3.125");
    CHECK(render(1.239, 2) == "1.23");
    CHECK(render(-1.239, 2) == "-1.23");
    CHECK(render(1.5, 3) == "1.5");
    CHECK(render(1e30) == "1e30");
    co::string line;
    line << "id=" << 7 << " value=" << co::decimal(1.239, 2);
    CHECK(line == "id=7 value=1.23");
}

TEST_CASE("[characterization][strings] full precision round trip in 9f4986a") {
    for (const double value : {0.1, -3.141592653589793, 1.0 / 3, 1.23e-12, 1.23e30}) {
        CAPTURE(value);
        const auto text = render(value);
        size_t used = 0;
        const double parsed = std::stod(text, &used);
        CHECK(used == text.size());
        // Allow two relative machine epsilons for formatting and parsing.
        const double tolerance = 2 * std::numeric_limits<double>::epsilon() * std::abs(value);
        CHECK(std::abs(parsed - value) <= tolerance);
    }
}
