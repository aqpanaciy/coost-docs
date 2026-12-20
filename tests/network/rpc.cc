// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include "catalog.h"

namespace {
struct Meter final : co::rpc_service {
    co::map<const char*, co::rpc_method_t> routes;
    Meter() {
        routes["Meter.read"] = [](json::any& req, json::any& res) {
            if (!req.get("key").is_int()) res.add_member("error", "integer required");
            else res.add_member("value", req.get("key").as_int());
        };
    }
    const char* name() const override { return "Meter"; }
    const co::map<const char*, co::rpc_method_t>& methods() const override { return routes; }
};

bool order_cycle(uint16 port, int price) {
    co::rpc_server server(local::host, port);
    server.add_service(catalog::service(price)).start();
    return local::run([&] {
        co::rpc_client client(local::host, port);
        json::any valid, zero, large, wrong;
        client.call(catalog::request({"box", 5}), valid);
        client.call(catalog::request({"box", 0}), zero);
        client.call(catalog::request({"box", 101}), large);
        auto req = catalog::request({"box", 5});
        req["item"]["units"] = "5";
        client.call(req, wrong);
        client.close();
        server.stop();
        return valid.get("amount").is_int() && valid.get("amount") == 5 * price &&
               zero.get("error") == "invalid item" && large.get("error") == "invalid item" &&
               wrong.get("error") == "invalid item";
    });
}
}

TEST_CASE("[characterization][rpc] manual method rejects invalid requests and unknown names") {
    REQUIRE(local::init());
    const auto port = local::port();
    REQUIRE(port != 0);
    co::rpc_server server(local::host, port);
    server.add_service(co::make_unique<Meter>()).start();
    json::any reply, invalid, unknown;
    REQUIRE(local::run([&] {
        co::rpc_client client(local::host, port);
        json::any request = {{"api", "Meter.read"}, {"key", 41}};
        client.call(request, reply);
        request["key"] = false;
        client.call(request, invalid);
        request["api"] = "Meter.missing";
        client.call(request, unknown);
        client.close();
        server.stop();
        return true;
    }));
    CHECK(reply.get("value") == 41);
    CHECK(invalid.get("error") == "integer required");
    CHECK(unknown.get("error") == "api not found");
}

TEST_CASE("[characterization][rpc] failed initial connection preserves a sentinel") {
    REQUIRE(local::init());
    // Bind without listen so another server cannot take this port.
    const auto fd = co::tcp_socket();
    REQUIRE(fd != local::invalid);
    defer(co::close(fd));
    REQUIRE(co::bind(fd, co::sockaddr(local::host, 0)) == 0);
    const auto port = local::bound_port(fd);
    REQUIRE(port != 0);
    CHECK(local::run([port] {
        // tag::offline[]
        co::rpc_client client("127.0.0.1", port);
        json::any req = {{"api", "Meter.read"}, {"key", 42}};
        json::any reply("sentinel");
        client.call(req, reply);
        client.close();
        return reply == "sentinel";
        // end::offline[]
    }));
}

TEST_CASE("[contract][generated] generated object and RPC preserve typed values") {
    REQUIRE(local::init());
    // tag::roundtrip[]
    const auto input = json::parse(R"({"sku":"kit","units":8})");
    shop::Item item{};
    item.from_json(input);
    const auto output = item.as_json();
    // end::roundtrip[]
    CHECK(item.sku == "kit");
    CHECK(item.units == 8);
    CHECK(output.get("units").is_int());
    CHECK(output.get("units") == 8);
    CHECK(output.get("sku") == "kit");
    const auto request = catalog::request(item);
    CHECK(request.get("api") == "Orders.total");
    CHECK(request.get("item", "sku") == "kit");
    CHECK(request.get("item", "units") == 8);
    const auto port = local::port();
    REQUIRE(port != 0);
    CHECK(order_cycle(port, 7));
}

TEST_CASE("[contract][generated] order service rejects invalid units and restarts") {
    REQUIRE(local::init());
    const auto port = local::port();
    REQUIRE(port != 0);
    REQUIRE(order_cycle(port, 2));
    CHECK(order_cycle(port, 11));
}

TEST_CASE("[characterization][rpc] refused connection can leave an earlier answer visible") {
    REQUIRE(local::init());
    const auto fd = co::tcp_socket();
    REQUIRE(fd != local::invalid);
    defer(co::close(fd));
    REQUIRE(co::bind(fd, co::sockaddr(local::host, 0)) == 0);
    const auto offline = local::bound_port(fd);
    REQUIRE(offline != 0);
    const auto online = local::port();
    REQUIRE(online != 0);
    co::rpc_server server(local::host, online);
    server.add_service(co::make_unique<Meter>()).start();
    CHECK(local::run([&] {
        co::rpc_client good(local::host, online), bad(local::host, offline);
        json::any request = {{"api", "Meter.read"}, {"key", 41}};
        json::any reply, fresh;
        good.call(request, reply);
        good.close();
        server.stop();
        if (reply.get("value") != 41) return false;
        request["key"] = 42;
        bad.call(request, reply);
        bad.call(request, fresh);
        bad.close();
        return reply.get("value") == 41 && fresh.is_null();
    }));
}
