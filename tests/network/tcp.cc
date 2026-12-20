// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include <array>
#include <cstdio>

namespace {
void exercise(const char* ip) {
    REQUIRE(local::init());
    const uint16 port = local::port(ip);
    REQUIRE(port != 0);
    std::fprintf(stderr, "host=%s port=%u phase=start\n", ip, unsigned(port));
    std::fflush(stderr);
    std::array<int, 3> replies{};
    int accepted = 0, closed = 0;
    co::tcp_server server(ip, port);
    server.on_connection([&](sock_t socket) {
        ++accepted;
        char data[2];
        while (co::recvn(socket, data, 2, local::ms) == 2) {
            if (co::send(socket, data, 2, local::ms) != 2) break;
        }
        if (co::close(socket) == 0) ++closed;
    }).start();
    co::wait_group done(3);
    for (int i = 0; i < 3; ++i) {
        co::go([&, i, done] {
            co::tcp_client client(ip, port);
            if (client.connect(local::ms)) {
                for (int j = 0; j < 3; ++j) {
                    const char request[] = {char(i), char(j)};
                    char response[2];
                    if (client.send(request, 2, local::ms) != 2 ||
                        client.recvn(response, 2, local::ms) != 2 ||
                        response[0] != i || response[1] != j) break;
                    ++replies[i];
                }
            }
            client.close();
            if (client.connected()) replies[i] = -1;
            done.done();
        });
    }
    const bool stopped = local::run([&] {
        done.wait();
        if (!local::drain(server)) std::_Exit(125);
        std::fputs("phase=stop\n", stderr);
        std::fflush(stderr);
        server.stop();
        co::tcp_client probe(ip, port);
        return !probe.connect(250) && !probe.connected();
    });
    CHECK(stopped);
    CHECK(accepted == 3);
    CHECK(closed == 3);
    CHECK(server.conn_num() == 0);
    for (int n : replies) CHECK(n == 3);
}
}

TEST_CASE("[contract][tcp] IPv4 clients finish before native stop") { exercise("127.0.0.1"); }
TEST_CASE("[regression][tcp] IPv6 stop returns without a helper connection") { exercise("::1"); }

namespace {
void reconnect(const char* ip) {
    REQUIRE(local::init());
    const auto port = local::port(ip);
    REQUIRE(port != 0);
    co::tcp_server server(ip, port);
    int accepted = 0;
    server.on_connection([&](sock_t socket) {
        const char serial = char(++accepted);
        co::send(socket, &serial, 1, local::ms);
        co::close(socket);
    }).start();
    const bool success = local::run([&] {
        co::tcp_client client(ip, port);
        bool valid = true;
        for (int i = 1; i <= 3; ++i) {
            char response = 0;
            const bool ok = client.connect(local::ms) && client.connected() &&
                client.recvn(&response, 1, local::ms) == 1 && response == i;
            client.disconnect();
            valid = valid && ok && !client.connected();
        }
        if (!local::drain(server)) std::_Exit(125);
        server.stop();
        return valid && !client.connect(500) && !client.connected();
    });
    CHECK(success);
    CHECK(accepted == 3);
    CHECK(server.conn_num() == 0);
}
}

TEST_CASE("[contract][tcp] same IPv4 client reconnects until stop") { reconnect("127.0.0.1"); }
TEST_CASE("[regression][tcp] same IPv6 client reconnects until stop") { reconnect("::1"); }
