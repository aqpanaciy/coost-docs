// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>
#include <utility>

namespace {
void check_bytes(const co::string& value, const std::string& expected) {
    REQUIRE(value.size() == expected.size());
    CHECK(std::string(value.c_str(), value.size()) == expected);
    CHECK(value.c_str()[value.size()] == '\0');
}
}

TEST_CASE("[contract][strings] assignment respects the source length and overlapping suffixes") {
    const std::string source("abc\0def", 7);
    const char* text = source.c_str();
    co::string value("old");
    value = text;
    check_bytes(value, "abc");
    value = source;
    check_bytes(value, source);
    value.assign(text);
    check_bytes(value, "abc");
    value.assign(source);
    check_bytes(value, source);
    const auto saved = source.substr(2);
    value.assign(value.data() + 2, value.size() - 2);
    check_bytes(value, saved);
    value.assign(12, 'x');
    check_bytes(value, std::string(12, 'x'));
    value.assign(0, 'x');
    check_bytes(value, "");
}

TEST_CASE("[contract][strings] ensure and shrink preserve binary data and terminator space") {
    const std::string prefix("A\0B", 3);
    const std::string suffix(64, 'x');
    co::string value(prefix);
    const size_t before = value.capacity();
    REQUIRE(before < prefix.size() + suffix.size() + 1);
    value.ensure(suffix.size());
    CHECK(value.capacity() >= prefix.size() + suffix.size() + 1);
    check_bytes(value, prefix);
    const auto room = value.capacity();
    value.append(suffix);
    CHECK(value.capacity() == room);
    check_bytes(value, prefix + suffix);
    value.reserve(512);
    const auto reserved = value.capacity();
    value.shrink_to_fit();
    CHECK(value.capacity() < reserved);
    CHECK(value.capacity() > value.size());
    check_bytes(value, prefix + suffix);
}

TEST_CASE("[contract][strings] zero clear accepts empty strings and allows reuse") {
    co::string value;
    value.zero_clear();
    CHECK(value.empty());
    value.reserve(32);
    value.assign("abc\0def", 7);
    value.zero_clear();
    CHECK(value.empty());
    check_bytes(value, "");
    value.zero_clear();
    value.append("next");
    check_bytes(value, "next");
}

TEST_CASE("[contract][strings] const access reads only live bytes") {
    const co::string single("x");
    CHECK(single.front() == 'x');
    CHECK(single.back() == 'x');
    CHECK(single[0] == 'x');
    const co::string binary("A\0B", 3);
    CHECK(binary.front() == 'A');
    CHECK(binary.back() == 'B');
    CHECK(binary[0] == 'A');
    CHECK(binary[1] == '\0');
    CHECK(binary[2] == 'B');
}

TEST_CASE("[contract][strings] swap exchanges both owners even with an rvalue") {
    const std::string bytes("A\0B", 3);
    co::string first, second;
    {
        co::string a(bytes), b(bytes);
        first.swap(a);
        check_bytes(first, bytes);
        CHECK(a.empty());
        second.swap(std::move(b));
        check_bytes(second, bytes);
        CHECK(b.empty());
        a.assign("other");
        second.swap(std::move(a));
        check_bytes(a, bytes);
        check_bytes(second, "other");
    }
    check_bytes(first, bytes);
    check_bytes(second, "other");
}

TEST_CASE("[contract][strings] unchecked append grows from independent sources") {
    const std::string field = std::string(64, 'x') + std::string("\0B", 2);
    co::string counted(":"), terminated(":");
    REQUIRE(counted.capacity() < field.size());
    REQUIRE(terminated.capacity() < 64);
    counted.append_nomchk(field.data(), field.size());
    terminated.append_nomchk(field.c_str());
    check_bytes(counted, ":" + field);
    check_bytes(terminated, ":" + std::string(64, 'x'));
}

TEST_CASE("[contract][strings] chained addition preserves counted fields") {
    co::string out("id");
    const std::string field("A\0B", 3);
    auto& result = ((out += ':') += "x\0y") += field;
    CHECK(&result == &out);
    check_bytes(out, "id:x" + field);
}
