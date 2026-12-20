// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/mem.h"
#include <cstdio>
#include <utility>
#include <initializer_list>

namespace {
struct Root {
    int value;
    explicit Root(int n) : value(n) {}
    ~Root() { std::puts("root"); }
};

struct Dependent {
    Root* root;
    explicit Dependent(Root* p) : root(p) {}
    ~Dependent() { std::printf("dependent %d\n", root->value); }
};

struct Base {
    virtual ~Base() = default;
    virtual int read() const = 0;
};

struct Item final : Base {
    int& deaths;
    int value = 7;
    explicit Item(int& n) : deaths(n) {}
    Item(const Item&) = delete;
    ~Item() override { ++deaths; }
    int read() const override { return value; }
};

template<class Owner>
void check_swap(Owner& a, Owner& b, bool rvalue) {
    auto* x = a.get();
    auto* y = b.get();
    if (rvalue) a.swap(std::move(b));
    else a.swap(b);
    CHECK(a.get() == y);
    CHECK(b.get() == x);
}
}

TEST_CASE("[characterization][memory] root outlives a static dependent in dd7760f") {
    auto* root = co::make_rootic<Root>(41);
    CHECK(root->value == 41);
    co::make_static<Dependent>(root);
    std::puts("returning");
}

TEST_CASE("[contract][memory] unique access distinguishes empty and live pointers") {
    co::unique<int> empty, nil(nullptr);
    CHECK(empty == nullptr);
    CHECK_FALSE(nil != nullptr);
    int other = 1;
    auto owner = co::make_unique<int>(5);
    REQUIRE(owner.get() != nullptr);
    CHECK(owner == owner.get());
    CHECK(owner != &other);
    auto item = co::make_unique<std::pair<int, int>>(2, 4);
    item->second = 9;
    CHECK((*item).second == 9);
}

TEST_CASE("[contract][memory] unique lvalues transfer ownership on construction and assignment") {
    int incoming = 0, replaced = 0;
    {
        auto source = co::make_unique<Item>(incoming);
        auto* p = source.get();
        co::unique<Item> middle(source);
        CHECK_FALSE(source);
        CHECK(middle.get() == p);
        auto target = co::make_unique<Item>(replaced);
        target = middle;
        CHECK_FALSE(middle);
        CHECK(target.get() == p);
        CHECK(replaced == 1);
        CHECK(incoming == 0);
    }
    CHECK(incoming == 1);
    CHECK(replaced == 1);
}

TEST_CASE("[contract][memory] derived unique transfers to a virtual base") {
    for (bool move : {false, true}) {
        for (bool assign : {false, true}) {
            CAPTURE(move);
            CAPTURE(assign);
            int incoming = 0, replaced = 0;
            {
                auto source = co::make_unique<Item>(incoming);
                Base* saved = source.get();
                using Owner = co::unique<Base>;
                Owner target = assign ? Owner(co::make_unique<Item>(replaced))
                                      : (move ? Owner(std::move(source)) : Owner(source));
                if (assign) {
                    if (move) target = std::move(source);
                    else target = source;
                }
                CHECK_FALSE(source);
                REQUIRE(target.get() == saved);
                CHECK(target->read() == 7);
                CHECK(incoming == 0);
                CHECK(replaced == int(assign));
            }
            CHECK(incoming == 1);
            CHECK(replaced == int(assign));
        }
    }
}

TEST_CASE("[contract][memory] both unique swaps exchange owners without destruction") {
    for (bool move : {false, true}) {
        int x = 0, y = 0;
        {
            auto a = co::make_unique<Item>(x);
            auto b = co::make_unique<Item>(y);
            co::unique<Item> empty;
            check_swap(a, b, move);
            check_swap(a, empty, move);
            CHECK_FALSE(a);
            CHECK(x == 0);
            CHECK(y == 0);
        }
        CHECK(x == 1);
        CHECK(y == 1);
    }
}

TEST_CASE("[contract][memory] shared access observes writes through an alias") {
    co::shared<Item> empty, nil(nullptr);
    CHECK(empty == nullptr);
    CHECK_FALSE(nil != nullptr);
    int deaths = 0;
    Item other(deaths);
    auto a = co::make_shared<Item>(deaths);
    auto b = a;
    CHECK(a == b.get());
    CHECK(a != &other);
    a->value = 19;
    CHECK((*b).value == 19);
}

TEST_CASE("[contract][memory] shared move assignment preserves the incoming count") {
    int incoming = 0, replaced = 0;
    {
        auto a = co::make_shared<Item>(incoming);
        auto alias = a;
        auto b = co::make_shared<Item>(replaced);
        b = std::move(a);
        CHECK_FALSE(a);
        CHECK(b.get() == alias.get());
        CHECK(b.use_count() == 2);
        CHECK(replaced == 1);
        b.reset();
        CHECK(alias.use_count() == 1);
        CHECK(incoming == 0);
    }
    CHECK(incoming == 1);
    CHECK(replaced == 1);
}

TEST_CASE("[contract][memory] derived shared copies and moves retain the correct owners") {
    for (bool move : {false, true}) {
        for (bool assign : {false, true}) {
            CAPTURE(move);
            CAPTURE(assign);
            int incoming = 0, replaced = 0;
            {
                auto source = co::make_shared<Item>(incoming);
                Base* saved = source.get();
                using Owner = co::shared<Base>;
                Owner target = assign ? Owner(co::make_shared<Item>(replaced))
                                      : (move ? Owner(std::move(source)) : Owner(source));
                if (assign) {
                    if (move) target = std::move(source);
                    else target = source;
                }
                CHECK(source.get() == (move ? nullptr : saved));
                REQUIRE(target.get() == saved);
                CHECK(target->read() == 7);
                CHECK(target.use_count() == (move ? 1u : 2u));
                CHECK(replaced == int(assign));
                source.reset();
                CHECK(target.use_count() == 1);
                CHECK(incoming == 0);
            }
            CHECK(incoming == 1);
            CHECK(replaced == int(assign));
        }
    }
}

TEST_CASE("[contract][memory] shared swap keeps aliases and counts with the object") {
    for (bool move : {false, true}) {
        int x = 0, y = 0;
        {
            auto a = co::make_shared<Item>(x);
            auto alias = a;
            auto b = co::make_shared<Item>(y);
            co::shared<Item> empty;
            check_swap(a, b, move);
            CHECK(a.use_count() == 1);
            CHECK(b.use_count() == 2);
            check_swap(b, empty, move);
            CHECK(b.use_count() == 0);
            CHECK(empty.get() == alias.get());
            CHECK(empty.use_count() == 2);
            CHECK(x == 0);
            CHECK(y == 0);
        }
        CHECK(x == 1);
        CHECK(y == 1);
    }
}
