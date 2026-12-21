// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/clist.h"
#include "co/stl.h"
#include <vector>

TEST_CASE("[contract][containers] merging and moving nodes preserve identity") {
    co::clink a{}, b{}, c{};
    co::clist left{}, right{};
    left.push_front(&a);
    right.push_front(&c);
    right.push_front(&b);
    left.push_back(right);
    CHECK(right.empty());
    left.move_front(&c);
    left.move_back(&a);
    left.swap(right);
    CHECK(left.empty());
    std::vector<co::clink*> order;
    right.for_each([&](co::clink* node) { order.push_back(node); });
    REQUIRE(order.size() == 3);
    CHECK(order[0] == &c);
    CHECK(order[1] == &b);
    CHECK(order[2] == &a);
    left.push_front(right);
    CHECK(right.empty());
    CHECK(left.pop_back() == &a);
    CHECK(left.pop_front() == &c);
    CHECK(left.pop_front() == &b);
    CHECK(left.empty());
}

TEST_CASE("[contract][containers] keys compare contents and copies survive mutation") {
    char a[] = "key", b[] = "key";
    co::hash_map<const char*, int> table;
    table[a] = 4;
    table[b] += 5;
    CHECK(table.size() == 1);
    CHECK(table.at(a) == 9);
    CHECK(co::less<const char*>{}("aa", "ab"));
    CHECK(co::greater<const char*>{}("b", "ab"));
    CHECK(co::hash<const char*>{}(a) == co::hash<const char*>{}(b));
    co::string value("east");
    co::hash_set<co::string> seen;
    seen.insert(value);
    value.clear();
    CHECK(seen.count("east") == 1);
    co::priority_queue<int> queue;
    co::multiset<int> sorted;
    for (int i : {3, 5, 1, 5}) { queue.push(i); sorted.insert(i); }
    for (int i : {5, 5, 3, 1}) {
        REQUIRE(queue.top() == i);
        queue.pop();
    }
    CHECK(sorted.count(5) == 2);
    CHECK(*sorted.begin() == 1);
}

TEST_CASE("[contract][memory] allocator works across vector growth and rebinding") {
    co::stl_allocator<int> integers;
    co::stl_allocator<double> doubles(integers);
    CHECK(integers == doubles);
    CHECK_FALSE(integers != doubles);
    std::vector<int, co::stl_allocator<int>> values(integers);
    for (int i = 0; i < 513; ++i) values.push_back(3 * i);
    REQUIRE(values.size() == 513);
    CHECK(values.front() == 0);
    CHECK(values[256] == 768);
    CHECK(values.back() == 1536);
}

namespace {
template<class Queue>
void check_queue_format() {
    Queue q;
    co::string out("empty=");
    out << q;
    CHECK(out == "empty=[]");
    q.push(7);
    out.clear();
    out << q;
    CHECK(out == "[7]");
    q.push(-3);
    q.push(7);
    q.push(12);
    out.clear();
    out << q;
    CHECK(out == "[12,7,7,-3]");
    REQUIRE(q.size() == 4);
    for (int expected : {12, 7, 7, -3}) {
        REQUIRE_FALSE(q.empty());
        CHECK(q.top() == expected);
        q.pop();
    }
    CHECK(q.empty());
}
}

TEST_CASE("[regression][containers] formatting preserves a co priority queue") {
    check_queue_format<co::priority_queue<int>>();
}

TEST_CASE("[regression][containers] formatting preserves a standard priority queue") {
    check_queue_format<std::priority_queue<int>>();
}
