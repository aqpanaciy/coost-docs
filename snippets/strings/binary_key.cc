// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"
#include <sstream>
#include <string_view>
#include <unordered_map>

int main() {
    // tag::binary-key[]
    const char field[] = {'A', '\0', 'B'};
    co::string key;
    key.cat("id:", std::string_view(field, sizeof field));
    std::unordered_map<co::string, int> ids;
    ids.emplace(key, 7);
    ids.emplace(co::string("id:A\0C", 6), 9);
    std::ostringstream wire;
    wire << key;
    key.zero_clear();
    const co::string restored(wire.str());
    const auto id = ids.at(restored);
    co::println("bytes=", restored.size(), " keys=", ids.size(), " id=", id);
    // end::binary-key[]
    if (!key.empty() || wire.str() != std::string("id:A\0B", 6)) return 1;
    return ids.size() == 2 && id == 7 ? 0 : 2;
}
