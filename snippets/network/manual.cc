// SPDX-License-Identifier: MIT
#include "local.h"
#include "co/rpc.h"

// tag::manual[]
struct Size : co::rpc_service {
    co::map<const char*, co::rpc_method_t> table;
    Size() {
        table["Size.bytes"] = [](json::any& req, json::any& res) {
            const auto& s = req.get("text");
            if (!s.is_string()) res.add_member("error", "text required");
            else res.add_member("bytes", int(s.as_string().size()));
        };
    }
    const char* name() const override { return "Size"; }
    const co::map<const char*, co::rpc_method_t>&
    methods() const override { return table; }
};
// end::manual[]

int main(int argc, char** argv) {
    if (!local::setup(argc, argv)) return 1;
    auto port = local::port();
    if (!port) return 2;
    co::rpc_server server(local::host, port);
    server.add_service(co::make_unique<Size>()).start();
    return local::run([&] {
        co::rpc_client client(local::host, port);
        json::any req = {{"api", "Size.bytes"}, {"text", "seven"}};
        json::any res;
        client.call(req, res);
        client.close();
        server.stop();
        co::println("bytes=", res.get("bytes"));
        return res.get("bytes") == 5;
    }) ? 0 : 3;
}
