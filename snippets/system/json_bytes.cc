// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/print.h"
#include <string>

int main() {
    // tag::json-bytes[]
    json::any value;
    if (!value.parse_from(R"("A\u0000B")")) return 1;
    const std::string bytes("A\0B", 3);
    if (!value.is_string() || value != bytes || value == "A") {
        return 2;
    }
    const auto text = value.str();
    co::println("bytes=", value.string_size(), " json=", text);
    // end::json-bytes[]
    return text == R"("A\u0000B")" ? 0 : 3;
}
