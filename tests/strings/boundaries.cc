// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/string.h"
#include <string>

TEST_CASE("[contract][strings] self append uses the original suffix across growth") {
    for (size_t n : {1, 2, 15, 16, 17, 63, 64, 65, 4095, 4096, 4097}) {
        std::string source(n, 'a');
        for (size_t i = 0; i < n; ++i) source[i] += char(i % 23);
        for (size_t offset : {size_t(0), n / 2, n - 1}) {
            CAPTURE(n);
            CAPTURE(offset);
            co::string text(source);
            const auto* start = text.c_str();
            text.append(start + offset);
            CHECK(text == source + source.substr(offset));

            auto bytes = source;
            bytes[n / 2] = '\0';
            co::string binary(bytes);
            binary.append(binary.data() + offset, n - offset);
            CHECK(binary == bytes + bytes.substr(offset));
            co::string self(bytes);
            self.append(self);
            CHECK(self == bytes + bytes);
        }
    }
}

TEST_CASE("[contract][strings] slices and bounded searches match binary strings") {
    const std::string bytes("a\0bA\0ba\0b", 9);
    const co::string text(bytes);
    const std::string pattern("\0b", 2);
    const co::string needle(pattern);
    for (size_t pos = 0; pos <= bytes.size(); ++pos) {
        CAPTURE(pos);
        CHECK(text.substr(pos) == bytes.substr(pos));
        for (size_t count : {0, 1, 2, 9, 10}) {
            CHECK(text.substr(pos, count) == bytes.substr(pos, count));
        }
        const size_t expected = bytes.find(pattern, pos);
        CHECK(text.find(pattern, pos) == expected);
        CHECK(text.find(needle, pos) == expected);
        CHECK(text.find(pattern.data(), pos, pattern.size()) == expected);
    }
}

TEST_CASE("[contract][strings] set searches handle every start position") {
    const std::string bytes("xy\0AbyxA", 8);
    const co::string value(bytes);
    for (const std::string chars : {std::string("xA"), std::string("\0b", 2)}) {
        const co::string set(chars);
        for (size_t pos = 0; pos <= bytes.size() + 1; ++pos) {
            CAPTURE(pos);
            CHECK(value.find_first_of(chars, pos) == bytes.find_first_of(chars, pos));
            CHECK(value.find_first_of(set, pos) == bytes.find_first_of(chars, pos));
            CHECK(value.find_first_of(chars.data(), pos, chars.size()) == bytes.find_first_of(chars, pos));
            CHECK(value.find_first_of("xA", pos) == bytes.find_first_of("xA", pos));
            CHECK(value.find_first_not_of(chars, pos) == bytes.find_first_not_of(chars, pos));
            CHECK(value.find_first_not_of(set, pos) == bytes.find_first_not_of(chars, pos));
            CHECK(value.find_first_not_of(chars.data(), pos, chars.size()) == bytes.find_first_not_of(chars, pos));
            CHECK(value.find_first_not_of("xA", pos) == bytes.find_first_not_of("xA", pos));
            CHECK(value.find_last_of(chars, pos) == bytes.find_last_of(chars, pos));
            CHECK(value.find_last_of(set, pos) == bytes.find_last_of(chars, pos));
            CHECK(value.find_last_of(chars.data(), pos, chars.size()) == bytes.find_last_of(chars, pos));
            CHECK(value.find_last_of("xA", pos) == bytes.find_last_of("xA", pos));
            CHECK(value.find_last_not_of(chars, pos) == bytes.find_last_not_of(chars, pos));
            CHECK(value.find_last_not_of(set, pos) == bytes.find_last_not_of(chars, pos));
            CHECK(value.find_last_not_of(chars.data(), pos, chars.size()) == bytes.find_last_not_of(chars, pos));
            CHECK(value.find_last_not_of("xA", pos) == bytes.find_last_not_of("xA", pos));
            CHECK(value.find_first_not_of('x', pos) == bytes.find_first_not_of('x', pos));
            CHECK(value.find_last_not_of('x', pos) == bytes.find_last_not_of('x', pos));
        }
    }
}

TEST_CASE("[characterization][strings] reverse search bounds the final byte") {
    const std::string bytes("abcabc");
    const std::string pattern("bc");
    const co::string text(bytes), needle(pattern);
    for (size_t pos = 0; pos <= bytes.size() + 1; ++pos) {
        CAPTURE(pos);
        const auto expected = bytes.substr(0, pos + 1).rfind(pattern);
        CHECK(text.rfind('b', pos) == bytes.rfind('b', pos));
        CHECK(text.rfind("bc", pos, 2) == expected);
        CHECK(text.rfind("bc", pos) == expected);
        CHECK(text.rfind(needle, pos) == expected);
        CHECK(text.rfind(pattern, pos) == expected);
    }
    CHECK(text.rfind('a') == 3);
    // doctest binds operands by reference. Materialize the header constant.
    constexpr size_t missing = co::string::npos;
    CHECK(text.rfind("bc", 1) == missing);
    CHECK(bytes.rfind("bc", 1) == 1);
}

TEST_CASE("[contract][strings] binary append and comparisons use value semantics") {
    const std::string part("a\0b", 3);
    const co::string key(part);
    co::string text;
    text.append(part);
    CHECK(text == key);
    text += key;
    CHECK(text == part + part);
    CHECK(text.starts_with(part));
    CHECK(text.starts_with(key));
    CHECK(text.starts_with(part.data(), part.size()));
    CHECK(text.ends_with(part));
    CHECK(text.ends_with(key));
    CHECK(text.ends_with(part.data(), part.size()));
    CHECK(text.contains(part));
    CHECK(text.contains(key));
    CHECK(text.contains('\0'));
    CHECK(text.compare(key) > 0);
    CHECK(text > key);
    CHECK(key < text);
    CHECK(key <= text);
    CHECK(text >= key);
    CHECK(key != text);
    CHECK(key + key == text);
    CHECK(text[1] == '\0');
    CHECK(text.front() == 'a');
    CHECK(text.back() == 'b');
    text.pop_back();
    text.push_back('c');
    CHECK(text == std::string("a\0ba\0c", 6));
}

TEST_CASE("[contract][strings] integer formatting preserves sign and field order") {
    char buffer[32];
    for (int n : {-2147483647, -1, 0, 7, 2147483647}) {
        const auto length = co::itoa(n, buffer, sizeof buffer);
        REQUIRE(length <= sizeof buffer);
        CHECK(std::string(buffer, length) == std::to_string(n));
        co::string text;
        text << n << ':' << 42u;
        CHECK(text == std::to_string(n) + ":42");
    }
    const auto length = co::utoh(255u, buffer, sizeof buffer);
    CHECK(std::string(buffer, length) == "0xff");
}

namespace strings_test {
const size_t* missing_position();
}

TEST_CASE("[regression][strings] npos has one address across translation units") {
    constexpr size_t missing = co::string::npos;
    const auto* other = strings_test::missing_position();
    REQUIRE(other != nullptr);
    CHECK(other == &co::string::npos);
    CHECK(*other == std::string::npos);
    CHECK(missing == std::string::npos);
}
