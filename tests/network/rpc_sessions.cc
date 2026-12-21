// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include "co/rpc.h"
#include <array>
#include <cstring>
#include <string>
#include <vector>

namespace {
struct Counter final : co::rpc_service {
    int& deaths;
    co::map<const char*, co::rpc_method_t> routes;
    Counter(int& calls, int& destroyed) : deaths(destroyed) {
        routes["Counter.next"] = [&calls](json::any& req, json::any& res) {
            ++calls;
            res.add_member("result", req.get("n").as_int() + 1);
        };
    }
    ~Counter() override { ++deaths; }
    const char* name() const override { return "Counter"; }
    const co::map<const char*, co::rpc_method_t>& methods() const override { return routes; }
};

// A small independent peer for the frames emitted by dd7760f.
// Only the short messages used here are accepted.
bool read_request(sock_t fd, std::string& body) {
    unsigned char header[8]{};
    if (co::recvn(fd, header, 8, local::ms) != 8) return false;
    const unsigned char prefix[] = {0, 0, 0x77, 0x77, 0, 0, 0};
    if (std::memcmp(header, prefix, sizeof prefix) != 0 || !header[7]) return false;
    body.resize(header[7]);
    return co::recvn(fd, body.data(), header[7], local::ms) == header[7];
}

bool reply(sock_t fd, const std::string& body) {
    if (body.empty() || body.size() > 255) return false;
    unsigned char header[] = {0, 0, 0x77, 0x77, 0, 0, 0, static_cast<unsigned char>(body.size())};
    const int n = static_cast<int>(body.size());
    return co::send(fd, header, 8, local::ms) == 8 &&
           co::send(fd, body.data(), n, local::ms) == n;
}

template<class Peer, class Client>
void with_peer(Peer serve, Client exercise) {
    const auto port = local::port();
    REQUIRE(port != 0);
    co::tcp_server server(local::host, port);
    server.on_connection([&](sock_t fd) {
        defer(co::close(fd));
        serve(fd);
    }).start();
    REQUIRE(local::run([&] {
        exercise(port);
        if (!local::drain(server)) std::_Exit(125);
        server.stop();
        return true;
    }));
}
}

TEST_CASE("[contract][rpc] service dispatch and destruction follow the abstract interface") {
    REQUIRE(local::init());
    int calls = 0, deaths = 0;
    {
        co::rpc_server server(local::host, 0);
        co::unique<co::rpc_service> owner(co::make_unique<Counter>(calls, deaths));
        const auto& service = *owner;
        CHECK(std::string(service.name()) == "Counter");
        const auto& routes = service.methods();
        REQUIRE(routes.size() == 1);
        auto method = routes.find("Counter.next");
        REQUIRE(method != routes.end());
        json::any req = {{"n", 41}}, res;
        method->second(req, res);
        CHECK(res.get("result") == 42);
        CHECK(calls == 1);
        server.add_service(std::move(owner));
        CHECK_FALSE(owner);
        CHECK(deaths == 0);
    }
    CHECK(deaths == 1);
}

TEST_CASE("[characterization][rpc] loopback server routes one method and rejects unknown names in dd7760f") {
    REQUIRE(local::init());
    const auto port = local::port();
    REQUIRE(port != 0);
    int calls = 0, deaths = 0;
    json::any answer, missing;
    {
        co::rpc_server server(local::host, port);
        server.add_service(co::make_unique<Counter>(calls, deaths)).start();
        REQUIRE(local::run([&] {
            co::rpc_client client(local::host, port);
            json::any req = {{"api", "Counter.next"}, {"n", 9}};
            client.call(req, answer);
            req["api"] = "Counter.unknown";
            client.call(req, missing);
            client.close();
            server.stop();
            return true;
        }));
    }
    CHECK(answer.get("result") == 10);
    CHECK(missing.get("error") == "api not found");
    CHECK(calls == 1);
    CHECK(deaths == 1);
    CHECK(local::run([port] {
        co::tcp_client probe(local::host, port);
        return !probe.connect(500) && !probe.connected();
    }));
}

TEST_CASE("[characterization][rpc] copied clients own separate sessions and reconnect after close in dd7760f") {
    REQUIRE(local::init());
    int sessions = 0, closed = 0;
    std::array<int, 4> ids{};
    with_peer([&](sock_t fd) {
        const int id = ++sessions;
        std::string body;
        for (int i = 0; i < (id == 2 ? 2 : 1); ++i) {
            if (!read_request(fd, body) || body != R"({"api":"id"})") return;
            if (!reply(fd, "{\"id\":" + std::to_string(id) + "}")) return;
        }
        char byte;
        if (co::recv(fd, &byte, 1, local::ms) == 0) ++closed;
    }, [&](uint16 port) {
        auto query = [](co::rpc_client& client) {
            json::any req = {{"api", "id"}}, res;
            client.call(req, res);
            return res.get("id").as_int();
        };
        co::rpc_client first(local::host, port);
        ids[0] = query(first);
        co::rpc_client copy(first);
        ids[1] = query(copy);
        first.close();
        ids[2] = query(copy);
        ids[3] = query(first);
        first.close();
        // Leave the copy connected. Its peer must see EOF on scope exit.
    });
    CHECK(sessions == 3);
    CHECK(closed == 3);
    CHECK(ids[0] == 1);
    CHECK(ids[1] == 2);
    CHECK(ids[2] == 2);
    CHECK(ids[3] == 3);

    const auto fd = co::tcp_socket();
    REQUIRE(fd != local::invalid);
    defer(co::close(fd));
    REQUIRE(co::bind(fd, co::sockaddr(local::host, 0)) == 0);
    const auto port = local::bound_port(fd);
    REQUIRE(port != 0);
    json::any fresh, sentinel("old");
    REQUIRE(local::run([&] {
        co::rpc_client offline(local::host, port);
        json::any req = {{"api", "id"}};
        offline.call(req, fresh);
        offline.call(req, sentinel);
        offline.close();
        return true;
    }));
    CHECK(fresh.is_null());
    CHECK(sentinel == "old");
}

TEST_CASE("[characterization][rpc] ping sends one request and consumes its own response in dd7760f") {
    REQUIRE(local::init());
    REQUIRE(flag::set_value("rpc_recv_timeout", "500"));
    std::vector<std::string> requests;
    int sessions = 0;
    bool closed = false, timed_out = false, before_destruction = false;
    co::event dropped;
    json::any result;
    with_peer([&](sock_t fd) {
        const int id = ++sessions;
        std::string body;
        if (!read_request(fd, body)) return;
        requests.push_back(body);
        if (id == 1) {
            if (!reply(fd, R"({"res":"pong"})") || !read_request(fd, body)) return;
            requests.push_back(body);
            if (!reply(fd, R"({"answer":42})")) return;
        }
        // The second peer withholds its reply until the client disconnects.
        char byte;
        const bool eof = co::recv(fd, &byte, 1, 2500) == 0;
        if (id == 1) closed = eof;
        else { timed_out = eof; dropped.notify_one(); }
    }, [&](uint16 port) {
        co::rpc_client client(local::host, port);
        // tag::ping-followup[]
        client.ping();
        json::any req = {{"api", "read"}};
        client.call(req, result);
        // end::ping-followup[]
        client.close();
        client.ping();
        before_destruction = dropped.wait(3000);
    });
    REQUIRE(sessions == 2);
    REQUIRE(requests.size() == 3);
    CHECK(requests[0] == R"({"api":"ping"})");
    CHECK(requests[1] == R"({"api":"read"})");
    CHECK(requests[2] == R"({"api":"ping"})");
    CHECK(result.get("answer") == 42);
    CHECK(closed);
    CHECK(timed_out);
    CHECK(before_destruction);
}
