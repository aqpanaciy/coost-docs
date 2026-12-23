// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "co/stl.h"
#include <string>
#include <utility>

namespace {
template<class T>
void check_output(const T& source, const std::string& expected, const std::string& alternate = {}) {
    const T saved(source);
    co::string& (*put)(co::string&, const T&) = co::operator<<;
    co::string dest("id:");
    std::string prefix("id:");
    for (int i = 0; i < 2; ++i) {
        CHECK(&put(dest, source) == &dest);
        const std::string actual(dest.data(), dest.size());
        const bool matches = actual == prefix + expected ||
                             (!alternate.empty() && actual == prefix + alternate);
        CAPTURE(actual);
        CHECK(matches);
        CHECK((source == saved));
        prefix = actual;
    }
}

template<class T>
void sequences() {
    check_output(T{}, "[]");
    check_output(T{2}, "[2]");
    check_output(T{2, 1, 2}, "[2,1,2]");
}

template<class T>
void sets(bool ordered) {
    check_output(T{}, "{}");
    check_output(T{2}, "{2}");
    check_output(T{2, 1, 2}, "{1,2}", ordered ? "" : "{2,1}");
}

template<class T>
void maps(bool ordered) {
    check_output(T{}, "{}");
    check_output(T{{2, 8}}, "{2:8}");
    check_output(T{{2, 8}, {1, 7}}, "{1:7,2:8}", ordered ? "" : "{2:8,1:7}");
}
}

TEST_CASE("[characterization][containers] sequence output preserves order and duplicates in da8f57a") {
    sequences<co::vector<int>>();
    sequences<std::vector<int>>();
    sequences<co::deque<int>>();
    sequences<std::deque<int>>();
    sequences<co::list<int>>();
    sequences<std::list<int>>();
}

TEST_CASE("[characterization][containers] set output contains each distinct key once in da8f57a") {
    sets<co::set<int>>(true);
    sets<std::set<int>>(true);
    sets<co::hash_set<int>>(false);
    sets<std::unordered_set<int>>(false);
}

TEST_CASE("[characterization][containers] pair output separates both fields in da8f57a") {
    check_output(std::pair<int, int>{2, 7}, "2:7");
    check_output(std::pair<int, int>{-1, 0}, "-1:0");
}

TEST_CASE("[characterization][containers] map output keeps keys paired with values in da8f57a") {
    maps<co::map<int, int>>(true);
    maps<std::map<int, int>>(true);
    maps<co::hash_map<int, int>>(false);
    maps<std::unordered_map<int, int>>(false);
}
