// SPDX-License-Identifier: MIT
#include "catalog.h"

namespace catalog {
// tag::request[]
json::any request(const shop::Item& item) {
    json::any req;
    req.add_member("api", "Orders.total");
    req.add_member("item", item.as_json());
    return req;
}
// end::request[]
}
