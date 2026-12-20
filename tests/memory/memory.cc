// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/align.h"
#include "co/defer.h"
#include "co/mem.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

TEST_CASE("[contract][memory] rounding stays on adjacent boundaries") {
    for (size_t n : {63, 64, 65}) {
        CHECK(co::align_up<64>(n) == (n + 63) / 64 * 64);
        CHECK(co::align_down(n, 64) == n / 64 * 64);
    }
}

TEST_CASE("[contract][memory] aligned allocations satisfy each supported boundary") {
    constexpr size_t n = 377;
    for (size_t a = 1; a <= 256; a *= 2) {
        CAPTURE(a);
        auto* p = co::alloc(n, a);
        REQUIRE(p != nullptr);
        defer(co::free(p, n));
        CHECK(reinterpret_cast<uintptr_t>(p) % a == 0);
        auto* z = static_cast<unsigned char*>(co::zalloc(n, a));
        REQUIRE(z != nullptr);
        defer(co::free(z, n));
        CHECK(reinterpret_cast<uintptr_t>(z) % a == 0);
        CHECK(std::all_of(z, z + n, [](unsigned char b) { return b == 0; }));
    }
}

TEST_CASE("[contract][memory] growth preserves the old bytes") {
    std::array<unsigned char, 127> bytes{};
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = i + 1;
    size_t n = bytes.size();
    auto* p = static_cast<unsigned char*>(co::alloc(n));
    REQUIRE(p != nullptr);
    defer(co::free(p, n));
    std::copy(bytes.begin(), bytes.end(), p);
    for (size_t target : {128, 512, 65536}) {
        auto* next = static_cast<unsigned char*>(co::realloc(p, n, target));
        REQUIRE(next != nullptr);
        p = next;
        n = target;
        CHECK(std::equal(bytes.begin(), bytes.end(), p));
        std::fill(p + bytes.size(), p + n, 0);
    }
}

namespace {
struct Record {
    int& live;
    int& destroyed;
    Record(int& l, int& d) : live(l), destroyed(d) { ++live; }
    ~Record() { --live; ++destroyed; }
};
struct StaticRecord {
    int value;
    explicit StaticRecord(int n) : value(n) { std::puts("created"); }
    ~StaticRecord() { std::puts("destroyed"); }
};
}

TEST_CASE("[contract][memory] manual destruction matches construction") {
    int live = 0, destroyed = 0;
    auto* p = co::_new<Record>(live, destroyed);
    CHECK(live == 1);
    co::_delete(p);
    CHECK(live == 0);
    CHECK(destroyed == 1);
}

TEST_CASE("[contract][memory] moving unique transfers destruction") {
    int live = 0, destroyed = 0;
    {
        auto first = co::make_unique<Record>(live, destroyed);
        auto* ptr = first.get();
        auto last = std::move(first);
        CHECK(!first);
        CHECK(last.get() == ptr);
        CHECK(live == 1);
        last.reset();
        CHECK(!last);
        CHECK(live == 0);
        last.reset();
    }
    CHECK(destroyed == 1);
}

TEST_CASE("[contract][memory] shared destroys only at last release") {
    int live = 0, destroyed = 0;
    {
        auto first = co::make_shared<Record>(live, destroyed);
        auto copy = first;
        auto last = std::move(copy);
        CHECK(!copy);
        CHECK(last.use_count() == 2);
        CHECK(first.get() == last.get());
        first.reset();
        CHECK(last.use_count() == 1);
        CHECK(live == 1);
        CHECK(destroyed == 0);
    }
    CHECK(live == 0);
    CHECK(destroyed == 1);
}

TEST_CASE("[characterization][memory] static destructor runs once after the test") {
    auto* record = co::make_static<StaticRecord>(17);
    CHECK(record->value == 17);
    std::puts("returning");
}

TEST_CASE("[contract][memory] defer runs in reverse order on both exits") {
    for (bool early : {true, false}) {
        std::string trace;
        auto work = [&] {
            defer(trace += '1');
            trace += 'a';
            defer(trace += '2');
            if (early) return;
            trace += 'b';
        };
        work();
        CHECK(trace == (early ? "a21" : "ab21"));
    }
}

TEST_CASE("[contract][memory] assignment releases the replaced owner exactly once") {
    int live = 0, destroyed = 0;
    {
        auto a = co::make_unique<Record>(live, destroyed);
        auto b = co::make_unique<Record>(live, destroyed);
        auto* saved = a.get();
        b = std::move(a);
        CHECK(!a);
        CHECK(b.get() == saved);
        CHECK(live == 1);
        CHECK(destroyed == 1);
    }
    CHECK(live == 0);
    CHECK(destroyed == 2);
    {
        auto a = co::make_shared<Record>(live, destroyed);
        auto b = co::make_shared<Record>(live, destroyed);
        b = a;
        CHECK(live == 1);
        CHECK(destroyed == 3);
        CHECK(b.ref_count() == 2);
        a.reset();
        CHECK(b.ref_count() == 1);
        CHECK(live == 1);
    }
    CHECK(live == 0);
    CHECK(destroyed == 4);
}

TEST_CASE("[contract][memory] page boundary growth preserves the entire prefix") {
    for (size_t n : {15, 16, 17, 4095, 4096, 4097, 65535, 65536, 65537}) {
        CAPTURE(n);
        size_t size = n;
        auto* bytes = static_cast<unsigned char*>(co::zalloc(size));
        REQUIRE(bytes != nullptr);
        defer(co::free(bytes, size));
        CHECK(std::all_of(bytes, bytes + n, [](unsigned char c) { return !c; }));
        for (size_t i = 0; i < n; ++i) bytes[i] = static_cast<unsigned char>(i % 251);
        auto* next = static_cast<unsigned char*>(co::realloc(bytes, n, n + 17));
        REQUIRE(next != nullptr);
        size += 17;
        bytes = next;
        size_t matched = 0;
        while (matched < n && bytes[matched] == matched % 251) ++matched;
        CHECK(matched == n);
    }
}

TEST_CASE("[contract][memory] virtual storage starts zeroed and duplication takes a copy") {
    constexpr size_t bytes = 4097;
    auto* p = static_cast<unsigned char*>(co::valloc(bytes));
    REQUIRE(p != nullptr);
    defer(co::vfree(p, bytes));
    CHECK(std::all_of(p, p + bytes, [](unsigned char b) { return b == 0; }));
    char name[] = "entry";
    auto* copy = co::strdup(name);
    REQUIRE(copy != nullptr);
    defer(co::free(copy, sizeof name));
    name[0] = 'x';
    CHECK(std::string(copy) == "entry");
}

TEST_CASE("[contract][memory] integer limits and aligned pointers match standard bounds") {
    CHECK(co::max_uint8 == (std::numeric_limits<uint8>::max)());
    CHECK(co::max_int8 == (std::numeric_limits<int8>::max)());
    CHECK(co::min_int8 == (std::numeric_limits<int8>::min)());
    CHECK(co::max_uint16 == (std::numeric_limits<uint16>::max)());
    CHECK(co::max_int16 == (std::numeric_limits<int16>::max)());
    CHECK(co::min_int16 == (std::numeric_limits<int16>::min)());
    CHECK(co::max_uint32 == (std::numeric_limits<uint32>::max)());
    CHECK(co::max_int32 == (std::numeric_limits<int32>::max)());
    CHECK(co::min_int32 == (std::numeric_limits<int32>::min)());
    CHECK(co::max_uint64 == (std::numeric_limits<uint64>::max)());
    CHECK(co::max_int64 == (std::numeric_limits<int64>::max)());
    CHECK(co::min_int64 == (std::numeric_limits<int64>::min)());
    __cacheline_aligned unsigned char block[128];
    CHECK(reinterpret_cast<uintptr_t>(block) % co::cache_line_size == 0);
    for (size_t n = 0; n <= 64; ++n) {
        const auto up = (n + 15) / 16 * 16;
        const auto down = n / 16 * 16;
        CHECK(co::align_up(n, 16) == up);
        CHECK(co::align_down<16>(n) == down);
        CHECK(co::align_up(block + n, 16) == block + up);
        CHECK(co::align_down(block + n, 16) == block + down);
        CHECK(co::align_up<16>(block + n) == block + up);
        CHECK(co::align_down<16>(block + n) == block + down);
    }
}
