// SPDX-License-Identifier: MIT
#include "local.h"
#include "catalog.h"
#include "co/log.h"

DEF_int32(price, 7, "Unit price", p);

int main(int argc, char** argv) {
    if (!local::setup(argc, argv) || FLG_price < 1) return 1;
    auto port = local::port();
    if (!port) return 2;
    // tag::orders[]
    co::rpc_server server("127.0.0.1", port);
    server.add_service(catalog::service(FLG_price)).start();
    bool ok = local::run([&] {
        co::rpc_client client("127.0.0.1", port);
        json::any good, bad;
        client.call(catalog::request({"B2", 3}), good);
        client.call(catalog::request({"B2", 0}), bad);
        client.close();
        server.stop();
        co::println("amount=", good.get("amount"),
                    " error=", bad.get("error").as_string());
        return good.get("amount") == int64(FLG_price) * 3 &&
               bad.get("error") == "invalid item";
    });
    log::close();
    // end::orders[]
    return ok ? 0 : 3;
}
