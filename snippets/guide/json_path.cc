// SPDX-License-Identifier: MIT
#include "co/json.h"
#include "co/print.h"

int main() {
    // tag::json-path[]
    json::any row;
    row.set("ids", 2, 7);
    auto doc = json::object();
    doc.add_member("row", row);
    const auto& ids = doc.get("row", "ids");
    co::println("ids=", ids, " source=", row);
    // end::json-path[]
    if (!row.is_null() || ids.array_size() != 3) return 1;
    if (!ids[0].is_null() || !ids[1].is_null() || ids[2] != 7) return 2;
}
