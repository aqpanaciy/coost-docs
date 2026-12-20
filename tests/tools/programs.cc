// SPDX-License-Identifier: MIT
#include "../child.h"
#include <regex>

TEST_CASE("[characterization][tools] both groups run by default") {
    REQUIRE(run_child(L"checks_example.exe") == 0);
    const auto text = contents("diagnostic.txt");
    CHECK(text.find("begin test: packet") != std::string::npos);
    CHECK(text.find("EXPECT_EQ(bytes, 3) passed") != std::string::npos);
    CHECK(text.find("begin test: queue_size") != std::string::npos);
    CHECK(text.find("EXPECT(queue.empty()) passed") != std::string::npos);
    CHECK(text.find("All tests passed!") != std::string::npos);
}

TEST_CASE("[characterization][tools] a group flag selects only packet") {
    REQUIRE(run_child(L"checks_example.exe", L"-packet") == 0);
    const auto text = contents("diagnostic.txt");
    CHECK(text.find("case length:") != std::string::npos);
    CHECK(text.find("EXPECT_EQ(bytes, 3) passed") != std::string::npos);
    CHECK(text.find("queue_size") == std::string::npos);
}

TEST_CASE("[characterization][tools] a failed expectation reports the case and values") {
    REQUIRE(run_child(L"checks_example.exe", L"-packet -inject") == 1);
    const auto text = contents("diagnostic.txt");
    CHECK(text.find("1 case from 1 test failed:") != std::string::npos);
    CHECK(text.find("In test packet:\n case length:") != std::string::npos);
    CHECK(text.find("checks.cc:") != std::string::npos);
    CHECK(text.find("EXPECT_EQ(bytes, 3) failed: 2 vs 3") != std::string::npos);
    CHECK(text.find("All tests passed!") == std::string::npos);
}

TEST_CASE("[characterization][tools] assembly compares equal strings and reports two rows") {
    REQUIRE(run_child(L"assembly_example.exe") == 0);
    const auto text = contents("diagnostic.txt");
    REQUIRE(text.find("verified id=42\n") == 0);
    // Compare column roles, never absolute timings or the order of speeds.
    const std::string number = R"(\s*(?:[<>]\s*)?[0-9]+(?:\.[0-9]+)?[KMG]?\s*\|)";
    const auto head = std::regex(R"(\|\s*assembly\s*\|\s*ns/iter\s*\|\s*iters/s\s*\|\s*speedup\s*\|)");
    CHECK(std::regex_search(text, head));
    CHECK(std::regex_search(text, std::regex(R"(\|\s*append\s*\|)" + number + number + R"(\s*-\s*\|)")));
    CHECK(std::regex_search(text, std::regex(R"(\|\s*stream\s*\|)" + number + number + number)));
}

TEST_CASE("[characterization][tools] comparison macros accept inclusive bounds") {
    REQUIRE(run_child(L"checks_example.exe", L"-packet") == 0);
    const auto text = contents("diagnostic.txt");
    for (const char* line : {"EXPECT_NE(bytes, 0)", "EXPECT_GE(bytes, 2)",
                             "EXPECT_LE(bytes, 3)", "EXPECT_GT(bytes, 1)", "EXPECT_LT(bytes, 4)"}) {
        CHECK(text.find(std::string(line) + " passed") != std::string::npos);
    }
}
