// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/mem.h"
#include <cstddef>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace {
using Alloc = co::stl_allocator<int>;
using Other = co::stl_allocator<long>;
using Traits = std::allocator_traits<Alloc>;

struct Counts {
    int created = 0;
    int copies = 0;
    int moves = 0;
    int destroyed = 0;
    int live = 0;
};

struct Item {
    Counts& counts;
    int value;

    Item(Counts& c, std::unique_ptr<int> token) : counts(c), value(*token) {
        ++counts.created;
        ++counts.live;
    }
    Item(const Item& x) : counts(x.counts), value(x.value) {
        ++counts.copies;
        ++counts.live;
    }
    Item(Item&& x) noexcept : counts(x.counts), value(std::exchange(x.value, -1)) {
        ++counts.moves;
        ++counts.live;
    }
    ~Item() {
        ++counts.destroyed;
        --counts.live;
    }
};
}

TEST_CASE("[contract][memory] allocator declares its types and supports rebinding") {
    // Check the allocator first: traits can synthesize missing members.
    static_assert(std::is_same_v<Alloc::value_type, int>);
    static_assert(std::is_same_v<Alloc::size_type, std::size_t>);
    static_assert(std::is_same_v<Alloc::difference_type, std::ptrdiff_t>);
    static_assert(std::is_same_v<Alloc::pointer, int*>);
    static_assert(std::is_same_v<Alloc::const_pointer, const int*>);
    static_assert(std::is_same_v<Alloc::reference, int&>);
    static_assert(std::is_same_v<Alloc::const_reference, const int&>);
    static_assert(std::is_same_v<Alloc::propagate_on_container_move_assignment, std::true_type>);
    static_assert(std::is_same_v<Alloc::is_always_equal, std::true_type>);
    static_assert(std::is_same_v<Traits::value_type, int>);
    static_assert(std::is_same_v<Traits::size_type, std::size_t>);
    static_assert(std::is_same_v<Traits::difference_type, std::ptrdiff_t>);
    static_assert(std::is_same_v<Traits::pointer, int*>);
    static_assert(std::is_same_v<Traits::const_pointer, const int*>);
    static_assert(std::is_same_v<Traits::propagate_on_container_move_assignment, std::true_type>);
    static_assert(std::is_same_v<Traits::is_always_equal, std::true_type>);
    static_assert(std::is_class_v<Alloc::rebind<long>> && sizeof(Alloc::rebind<long>) > 0);
    static_assert(std::is_same_v<Alloc::rebind<long>::other, Other>);
    static_assert(std::is_same_v<Traits::rebind_alloc<long>, Other>);
    static_assert(std::is_nothrow_default_constructible_v<Alloc>);
    static_assert(std::is_nothrow_copy_constructible_v<Alloc>);
    static_assert(std::is_nothrow_constructible_v<Alloc, const Other&>);
    static_assert(std::is_convertible_v<const Other&, Alloc>);

    const Alloc original;
    const Alloc copy(original);
    const Other rebound(copy);
    Alloc restored = rebound;
    CHECK(original == restored);
    int* p = Traits::allocate(restored, 1);
    REQUIRE(p != nullptr);
    Alloc owner(copy);
    Traits::construct(owner, p, 37);
    CHECK(*p == 37);
    Traits::destroy(owner, p);
    Traits::deallocate(owner, p, 1);
}

TEST_CASE("[contract][memory] allocator forwards values and reuses destroyed storage") {
    co::stl_allocator<Item> a;
    Counts counts;
    Item* p = a.allocate(2);
    REQUIRE(p != nullptr);
    auto token = std::make_unique<int>(37);
    a.construct(p, counts, std::move(token));
    CHECK(token == nullptr);
    CHECK(counts.created == 1);
    CHECK(counts.live == 1);
    CHECK(p->value == 37);

    a.construct(p + 1, *p);
    CHECK(counts.copies == 1);
    CHECK(counts.live == 2);
    CHECK(p->value == 37);
    CHECK(p[1].value == 37);
    a.destroy(p);
    CHECK(counts.live == 1);
    CHECK(counts.destroyed == 1);

    a.construct(p, std::move(p[1]));
    CHECK(counts.moves == 1);
    CHECK(counts.live == 2);
    CHECK(p->value == 37);
    CHECK(p[1].value == -1);
    a.destroy(p + 1);
    a.destroy(p);
    CHECK(counts.destroyed == 3);
    CHECK(counts.live == 0);
    a.deallocate(p, 2);
}

TEST_CASE("[contract][memory] allocator destroys an independently constructed object once") {
    Counts counts;
    alignas(Item) unsigned char storage[sizeof(Item)];
    auto* p = ::new (storage) Item(counts, std::make_unique<int>(9));
    CHECK(counts.live == 1);
    Alloc{}.destroy(p);
    CHECK(counts.destroyed == 1);
    CHECK(counts.live == 0);
}

TEST_CASE("[contract][memory] allocator addresses retain identity and constness") {
    const Alloc a;
    int x = 7;
    const int y = 12;
    static_assert(std::is_same_v<decltype(a.address(x)), int*>);
    static_assert(std::is_same_v<decltype(a.address(y)), const int*>);
    auto* ptr = a.address(x);
    REQUIRE(ptr == std::addressof(x));
    *ptr = 42;
    CHECK(x == 42);
    CHECK(a.address(y) == std::addressof(y));
}

TEST_CASE("[contract][memory] allocator capacity counts elements without allocating") {
    const auto limit = (std::numeric_limits<std::size_t>::max)();
    CHECK(co::stl_allocator<unsigned char>{}.max_size() == limit);
    CHECK(Alloc{}.max_size() == limit / sizeof(int));
}
