// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/print.h"

int main() {
    // tag::document[]
    json::any doc;
    if (!doc.parse_from(R"({"ids":[7,9],"note":null})")) return 1;
    const auto& id = doc.get("ids", 0);
    if (!id.is_int()) return 2;
    co::println("first=", id.as_int(), " note=", doc.has_member("note"));
    // end::document[]
}
