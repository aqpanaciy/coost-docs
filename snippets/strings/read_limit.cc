// SPDX-License-Identifier: MIT
#include "co/string.h"
#include "co/print.h"
#include <cstdint>
#include <limits>

// tag::limit[]
bool read_limit(co::string line, std::uint32_t& result) {
    const auto fields = co::split(line.trim(), '=', 1);
    if (fields.size() != 2 || fields[0] != "limit") return false;
    const auto& s = fields[1];
    if (s.empty() || (s.size() > 1 && s[0] == '0')) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
    }
    int error = 0;
    const auto n = co::stou64(s, &error);
    if (error || n > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    result = static_cast<std::uint32_t>(n);
    return true;
}
// end::limit[]

int main() {
    std::uint32_t n = 0;
    if (!read_limit("limit=0", n) || n != 0) return 1;
    if (!read_limit(" limit=4294967295 ", n) || n != 4294967295u) return 2;
    for (const char* bad : {"limit=", "limit=-1", "limit=010", "limit=2K",
                            "limit=1=2", "limit=4294967296", "limit=18446744073709551615",
                            "limit=18446744073709551616"}) {
        if (read_limit(bad, n)) return 3;
    }
    if (read_limit(co::string("limit=7\0x", 9), n) || n != 4294967295u) return 4;
    co::println("limit=", n);
}
