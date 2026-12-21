// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/path.h"
#include <string>

namespace {
// The suffix is part of the allocation but outside the supplied byte count.
struct PathCase {
    const char* input;
    const char* expected;
};
}

TEST_CASE("[contract][system] clean preserves relative parents and clamps rooted paths") {
    const PathCase rows[] = {
        {"", "."}, {"a///b/./c/", "a/b/c"}, {"a/../../b", "../b"},
        {"../../x", "../../x"}, {"/a/../../../x", "/x"}, {"/..", "/"}
    };
    for (const auto& row : rows) {
        CAPTURE(row.input);
        const co::string value(row.input);
        const std::string buffer = std::string(row.input) + "/extra";
        CHECK(path::clean(buffer.data(), value.size()) == row.expected);
        CHECK(path::clean(value) == row.expected);
    }
}

TEST_CASE("[contract][system] split keeps the last separator in the directory") {
    const auto verify = [](const char* input, const char* directory, const char* name) {
        CAPTURE(input);
        const co::string value(input);
        const std::string buffer = std::string(input) + "/extra";
        for (const auto& halves : {path::split(buffer.data(), value.size()),
                                   path::split(input), path::split(value)}) {
            CHECK(halves.first == directory);
            CHECK(halves.second == name);
        }
    };
    verify("", "", "");
    verify("name", "", "name");
    verify("/", "/", "");
    verify("one/two/file", "one/two/", "file");
    verify("one/two/", "one/two/", "");
}

TEST_CASE("[contract][system] dir cleans the parent within the supplied prefix") {
    const PathCase rows[] = {
        {"", "."}, {"file", "."}, {"/file", "/"}, {"a//b/../c/file", "a/c"},
        {"/a//b///", "/a/b"}, {"one/two", "one"}
    };
    for (const auto& row : rows) {
        CAPTURE(row.input);
        const co::string value(row.input);
        const std::string buffer = std::string(row.input) + "/extra/file";
        CHECK(path::dir(buffer.data(), value.size()) == row.expected);
        CHECK(path::dir(row.input) == row.expected);
        CHECK(path::dir(value) == row.expected);
    }
}

TEST_CASE("[contract][system] base strips trailing slashes and preserves UTF-8 bytes") {
    const PathCase rows[] = {
        {"", "."}, {"////", "/"}, {"a/b///", "b"}, {"name", "name"},
        {"a/\xc3\xa9", "\xc3\xa9"}
    };
    for (const auto& row : rows) {
        CAPTURE(row.input);
        const co::string value(row.input);
        const std::string buffer = std::string(row.input) + "/extra";
        CHECK(path::base(buffer.data(), value.size()) == row.expected);
        CHECK(path::base(row.input) == row.expected);
        CHECK(path::base(value) == row.expected);
    }
}

TEST_CASE("[contract][system] ext uses only the last suffix of the final element") {
    const PathCase rows[] = {
        {"", ""}, {"name", ""}, {"v1.2/name", ""}, {"a.tar.gz", ".gz"},
        {"end.", "."}, {"file.txt/", ""}, {"box/file.txt", ".txt"}
    };
    for (const auto& row : rows) {
        CAPTURE(row.input);
        const co::string value(row.input);
        const std::string buffer = std::string(row.input) + ".extra";
        CHECK(path::ext(buffer.data(), value.size()) == row.expected);
        CHECK(path::ext(row.input) == row.expected);
        CHECK(path::ext(value) == row.expected);
    }
}
