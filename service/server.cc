// SPDX-License-Identifier: MIT
#include "catalog.h"
#include "co/log.h"

namespace catalog {
struct Handler final : shop::Orders {
    explicit Handler(int price) : price(price) {}
    int price;

    // tag::total[]
    void total(json::any& req, json::any& res) override {
        const auto& data = req.get("item");
        const auto& qty = data.get("units");
        if (!data.get("sku").is_string() || !qty.is_int() ||
            qty.as_int64() < 1 || qty.as_int64() > 100) {
            log::warn("order rejected");
            res.add_member("error", "invalid item");
            return;
        }
        shop::Item item{};
        item.from_json(data);
        res.add_member("amount", int64(price) * item.units);
        log::info("order accepted units=", item.units);
    }
    // end::total[]
};

co::unique<co::rpc_service> service(int price) {
    return co::make_unique<Handler>(price);
}
}
