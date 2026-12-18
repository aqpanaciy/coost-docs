// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/clist.h"
#include "co/stl.h"
#include <algorithm>
#include <deque>
#include <map>
#include <vector>

TEST_CASE("[contract][containers] queue and counts match standard containers") {
    co::deque<int> queue;
    std::deque<int> reference;
    co::map<int, int> counts;
    std::map<int, int> expected;
    for (int value : {3, -1, 3, 5, -1}) {
        queue.push_back(value);
        reference.push_back(value);
    }
    while (!reference.empty()) {
        REQUIRE(!queue.empty());
        CHECK(queue.front() == reference.front());
        ++counts[queue.front()];
        ++expected[reference.front()];
        queue.pop_front();
        reference.pop_front();
    }
    CHECK(queue.empty());
    CHECK(std::equal(counts.begin(), counts.end(), expected.begin(), expected.end()));
}

TEST_CASE("[contract][containers] empty and single node operations preserve identity") {
    co::clink node{};
    co::clist list;
    CHECK(list.empty());
    CHECK(list.front() == nullptr);
    CHECK(list.back() == nullptr);
    CHECK(list.pop_front() == nullptr);
    CHECK(list.pop_back() == nullptr);
    list.push_back(&node);
    CHECK(list.front() == &node);
    CHECK(list.back() == &node);
    CHECK(list.pop_back() == &node);
    CHECK(list.empty());
}

TEST_CASE("[contract][containers] unlinking preserves order and external lifetime") {
    int destroyed = 0;
    struct Node : co::clink {
        int& count;
        explicit Node(int& n) : co::clink{}, count(n) {}
        ~Node() { ++count; }
    };
    {
        Node a(destroyed), b(destroyed), c(destroyed);
        co::clist list;
        for (auto* node : {&a, &b, &c}) list.push_back(node);
        list.erase(&b);
        std::vector<co::clink*> expected{&a, &c};
        for (auto* node : expected) CHECK(list.pop_front() == node);
        CHECK(list.empty());
        list.push_back(&b);
        list.clear();
        CHECK(list.empty());
        CHECK(destroyed == 0);
    }
    CHECK(destroyed == 3);
}
