// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/clist.h"
#include "co/stl.h"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

TEST_CASE("[contract][memory] allocator supports plain and hinted blocks of elements") {
    struct Element {
        int& live;
        size_t value;
        Element(int& n, size_t x) : live(n), value(x) { ++live; }
        ~Element() { --live; }
    };
    using Allocator = co::stl_allocator<Element>;
    using Hinted = Element* (Allocator::*)(Allocator::size_type, const void*);
#if __cplusplus >= 201703L
    using Plain = Element* (Allocator::*)(Allocator::size_type);
    static_assert(std::is_same_v<decltype(static_cast<Plain>(&Allocator::allocate)), Plain>);
    static_assert(std::is_same_v<decltype(static_cast<Hinted>(&Allocator::allocate)), Hinted>);
#else
    // A single signature supplies the default argument on legacy MSVC.
    static_assert(std::is_same_v<decltype(&Allocator::allocate), Hinted>);
#endif
    Allocator allocator;
    int live = 0;
    for (size_t count : {1, 37}) {
        for (bool hinted : {false, true}) {
            CAPTURE(count);
            CAPTURE(hinted);
            Element* p = hinted ? allocator.allocate(count, &live) : allocator.allocate(count);
            REQUIRE(p != nullptr);
            REQUIRE(reinterpret_cast<std::uintptr_t>(p) % alignof(Element) == 0);
            for (size_t i = 0; i < count; ++i) allocator.construct(p + i, live, 3 * i + 2);
            CHECK(live == static_cast<int>(count));
            CHECK(p[0].value == 2);
            CHECK(p[count - 1].value == 3 * count - 1);
            for (size_t i = count; i; --i) allocator.destroy(p + i - 1);
            CHECK(live == 0);
            allocator.deallocate(p, count);
        }
    }
}

TEST_CASE("[contract][containers] generic ordering agrees with integer comparisons") {
    co::less<int> less;
    co::greater<int> greater;
    for (int x : {-3, 0, 7}) {
        for (long long y : {-3, 0, 7}) {
            CHECK(less(x, y) == (x < y));
            CHECK(greater(x, y) == (x > y));
            CHECK(less(int(x), y + 0LL) == (x < y));
            CHECK(greater(int(x), y + 0LL) == (x > y));
        }
    }
}

TEST_CASE("[contract][containers] generic integer hash agrees with the standard library") {
    for (int x : {-1, 0, 17}) {
        const int copy = x;
        CHECK(co::hash<int>{}(x) == std::hash<int>{}(x));
        CHECK(co::hash<int>{}(copy) == co::hash<int>{}(x));
    }
}

TEST_CASE("[contract][containers] list multimap and set preserve sequence and multiplicity") {
    co::list<int> values{3, 1};
    values.insert(std::next(values.begin()), 2);
    const std::vector<int> descending{3, 2, 1}, ascending{1, 2, 3};
    CHECK(std::equal(values.begin(), values.end(), descending.begin(), descending.end()));
    values.erase(std::next(values.begin()));
    REQUIRE(values.size() == 2);
    CHECK(values.front() == 3);
    CHECK(values.back() == 1);
    values.erase(values.begin(), values.end());
    CHECK(values.empty());

    co::multimap<int, int> pairs{{2, 7}, {1, 4}, {2, 8}, {3, 9}};
    auto range = pairs.equal_range(2);
    REQUIRE(std::distance(range.first, range.second) == 2);
    CHECK(range.first->second == 7);
    CHECK(std::next(range.first)->second == 8);
    CHECK(pairs.erase(2) == 2);
    CHECK(pairs.count(2) == 0);

    co::set<int> keys{3, 2, 2, 1};
    CHECK_FALSE(keys.insert(3).second);
    CHECK(std::equal(keys.begin(), keys.end(), ascending.begin(), ascending.end()));
    keys.clear();
    CHECK(keys.empty());
}

TEST_CASE("[characterization][containers] intrusive head links to the tail in dd7760f") {
    struct Node : co::clink { int value = 0; };
    Node a{}, b{}, c{};
    a.value = 11;
    {
        co::clist list;
        CHECK(co::clist::null == nullptr);
        CHECK(list.front() == co::clist::null);
        CHECK(list.back() == co::clist::null);
        list.push_back(&a);
        CHECK(a.next == nullptr);
        CHECK(a.prev == &a);
        list.push_back(&b);
        list.push_back(&c);
        CHECK(a.next == &b);
        CHECK(b.next == &c);
        CHECK(c.next == nullptr);
        CHECK(c.prev == &b);
        CHECK(b.prev == &a);
        CHECK(a.prev == &c);
    }
    CHECK(a.value == 11);
    co::clist again;
    again.push_back(&a);
    CHECK(again.pop_front() == &a);
}

TEST_CASE("[contract][containers] rvalue list swap exchanges chains without sharing nodes") {
    for (bool left : {false, true}) {
        for (bool right : {false, true}) {
            co::clink a{}, b{}, c{}, d{};
            co::clist x, y;
            if (left) { x.push_back(&a); x.push_back(&b); }
            if (right) { y.push_back(&c); y.push_back(&d); }
            x.swap(std::move(y));
            CHECK(x.front() == (right ? &c : nullptr));
            CHECK(x.back() == (right ? &d : nullptr));
            CHECK(y.front() == (left ? &a : nullptr));
            CHECK(y.back() == (left ? &b : nullptr));
            if (right) {
                CHECK(x.pop_front() == &c);
                CHECK(x.pop_front() == &d);
            }
            CHECK(x.empty());
            if (left) {
                CHECK(y.pop_front() == &a);
                CHECK(y.pop_front() == &b);
            }
            CHECK(y.empty());
        }
    }
}
