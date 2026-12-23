// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/base64.h"
#include "co/byte_order.h"
#include "co/md5.h"
#include "co/murmur_hash.h"
#include "co/rand.h"
#include "co/sha256.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <thread>

namespace {
const unsigned char binary[] = {0, 255, 1};
}

TEST_CASE("[contract][encoding] Base64 matches padded and binary vectors") {
    CHECK(co::base64_encode("", 0).empty());
    CHECK(co::base64_decode("").empty());
    CHECK(co::base64_encode("f") == "Zg==");
    CHECK(co::base64_decode("Zg==") == "f");
    CHECK(co::base64_encode("fo") == "Zm8=");
    CHECK(co::base64_decode("Zm8=") == "fo");
    CHECK(co::base64_encode(binary, 3) == "AP8B");
    const auto decoded = co::base64_decode("AP8B");
    REQUIRE(decoded.size() == 3);
    CHECK(std::memcmp(decoded.data(), binary, 3) == 0);
}

TEST_CASE("[characterization][encoding] malformed padding yields an empty result") {
    CHECK(co::base64_decode("Zg=A").empty());
    CHECK(co::base64_decode("Zg=").empty());
}

TEST_CASE("[contract][encoding] network bytes are big endian") {
    const auto a = co::hton16(0x0123);
    const auto b = co::hton32(0x01234567);
    const auto c = co::hton64(0x0123456789abcdefULL);
    const unsigned char expected[] = {1, 35, 69, 103, 137, 171, 205, 239};
    CHECK(std::memcmp(&a, expected, 2) == 0);
    CHECK(std::memcmp(&b, expected, 4) == 0);
    CHECK(std::memcmp(&c, expected, 8) == 0);
    CHECK(co::ntoh16(a) == 0x0123);
    CHECK(co::ntoh32(b) == 0x01234567);
    CHECK(co::ntoh64(c) == 0x0123456789abcdefULL);
}

TEST_CASE("[contract][encoding] hex digests match fixed vectors") {
    // Independent vectors computed with Python hashlib.
    CHECK(co::md5sum("") == "d41d8cd98f00b204e9800998ecf8427e");
    CHECK(co::md5sum("abc") == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(co::md5sum(binary, 3) == "afb9b285695ee0ee62aa674ef510e70d");
    CHECK(co::sha256sum("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(co::sha256sum("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(co::sha256sum(binary, 3) == "47ffa3ea45a70b8a41c2c0825df323c00a8b7a01c1ea06083cc41dddcc001123");
}

TEST_CASE("[characterization][encoding] MurmurHash follows the native word width") {
    // Short inputs exercise the tail and finalization with a zero seed.
    static_assert(sizeof(size_t) == 4 || sizeof(size_t) == 8);
    CHECK(co::murmur_hash("", 0) == 0);
    CHECK(co::murmur_hash("abc", 3) == (sizeof(size_t) == 8 ? 0x9cc9c33498a95efbULL : 0x13577c9bU));
    CHECK(co::murmur_hash(binary, 3) == (sizeof(size_t) == 8 ? 0x0f41c64e67536be9ULL : 0x5206d42aU));
}

TEST_CASE("[characterization][random] explicit seeds reproduce sequences") {
    uint32 a = 1, b = 1;
    uint64 model = 1;
    for (int i = 0; i < 8; ++i) {
        model = (model * 16385) % 2147483647;
        CHECK(co::rand(a) == model);
        CHECK(co::rand(b) == model);
    }
    uint64 seed = 0;
    CHECK(co::rand64(seed) == 0xe220a8397b1dcdafULL);
    CHECK(co::rand64(seed) == 0x6e789e6aa1b965f4ULL);
}

TEST_CASE("[contract][random] generated values obey range and alphabet") {
    for (int i = 0; i < 32; ++i) {
        const auto n = co::rand();
        CHECK(n > 0);
        CHECK(n < 2147483647u);
    }
    CHECK(co::randstr(0u).empty());
    CHECK(co::randstr().size() == 15);
    const auto label = co::randstr("A-C0-2", 127);
    REQUIRE(label.size() == 127);
    CHECK(std::all_of(label.data(), label.data() + label.size(), [](char c) {
        return std::string("ABC012").find(c) != std::string::npos;
    }));
}

TEST_CASE("[characterization][random] random bytes stay inside the requested span") {
    for (size_t n : {0, 1, 7, 8, 9, 16, 17}) {
        std::array<char, 19> bytes;
        bytes.fill('!');
        co::randchars(bytes.data() + 1, n);
        CHECK(bytes.front() == '!');
        CHECK(std::all_of(bytes.begin() + 1, bytes.begin() + n + 1, [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '_' || c == '-';
        }));
        CHECK(std::all_of(bytes.begin() + n + 1, bytes.end(), [](char c) { return c == '!'; }));
    }
}

TEST_CASE("[contract][encoding] incremental digests match fixed binary vectors") {
    const std::string input("abc");
    const co::string text(input);
    {
        const std::string hex = "900150983cd24fb0d6963f7d28e17f72";
        const std::string bytes("\x90\x01\x50\x98\x3c\xd2\x4f\xb0\xd6\x96\x3f\x7d\x28\xe1\x7f\x72", 16);
        co::md5_ctx_t ctx{};
        co::md5_init(&ctx);
        co::md5_update(&ctx, "a", 1);
        co::md5_update(&ctx, "bc", 2);
        uint8 raw[16];
        co::md5_final(&ctx, raw);
        CHECK(std::string(reinterpret_cast<char*>(raw), sizeof raw) == bytes);
        char buffer[32];
        co::md5digest(input.data(), input.size(), buffer);
        CHECK(std::string(buffer, bytes.size()) == bytes);
        CHECK(co::md5digest(input.data(), input.size()) == bytes);
        CHECK(co::md5digest("abc") == bytes);
        CHECK(co::md5digest(input) == bytes);
        CHECK(co::md5digest(text) == bytes);
        co::md5sum(input.data(), input.size(), buffer);
        CHECK(std::string(buffer, sizeof buffer) == hex);
        CHECK(co::md5sum(input) == hex);
        CHECK(co::md5sum(text) == hex);
    }
    {
        const std::string hex = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        const std::string bytes("\xba\x78\x16\xbf\x8f\x01\xcf\xea\x41\x41\x40\xde\x5d\xae\x22\x23\xb0\x03\x61\xa3\x96\x17\x7a\x9c\xb4\x10\xff\x61\xf2\x00\x15\xad", 32);
        co::sha256_ctx_t ctx{};
        co::sha256_init(&ctx);
        co::sha256_update(&ctx, "a", 1);
        co::sha256_update(&ctx, "bc", 2);
        uint8 raw[32];
        co::sha256_final(&ctx, raw);
        CHECK(std::string(reinterpret_cast<char*>(raw), sizeof raw) == bytes);
        char buffer[64];
        co::sha256digest(input.data(), input.size(), buffer);
        CHECK(std::string(buffer, bytes.size()) == bytes);
        CHECK(co::sha256digest(input.data(), input.size()) == bytes);
        CHECK(co::sha256digest("abc") == bytes);
        CHECK(co::sha256digest(input) == bytes);
        CHECK(co::sha256digest(text) == bytes);
        co::sha256sum(input.data(), input.size(), buffer);
        CHECK(std::string(buffer, sizeof buffer) == hex);
        CHECK(co::sha256sum(input) == hex);
        CHECK(co::sha256sum(text) == hex);
    }
}

TEST_CASE("[contract][random] unseeded 64 bit samples survive decimal conversion") {
    for (int i = 0; i < 8; ++i) {
        const auto sample = co::rand64();
        static_assert(sizeof(sample) == 8);
        co::string decimal;
        decimal << sample;
        CHECK(decimal == std::to_string(sample));
    }
}

TEST_CASE("[regression][random] independent samples satisfy the public contract in a9f4d39") {
    struct Result {
        uint32 number;
        std::string text;
    };
    std::array<Result, 3> samples{};
    auto collect = [&](size_t i) {
        samples[i].number = co::rand();
        const auto text = co::randstr("D-F", 23);
        samples[i].text.assign(text.data(), text.size());
    };
    std::thread first(collect, 0);
    std::thread second(collect, 1);
    collect(2);
    first.join();
    second.join();

    for (const auto& sample : samples) {
        CHECK(sample.number > 0);
        CHECK(sample.number < 2147483647u);
        CHECK(sample.text.size() == 23);
        CHECK(std::all_of(sample.text.begin(), sample.text.end(),
                          [](char c) { return c >= 'D' && c <= 'F'; }));
    }
}
