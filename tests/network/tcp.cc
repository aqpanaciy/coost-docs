// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include <array>
#include <cstdio>

namespace {
void exercise(const char* ip, bool ipv6) {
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
        co::wait_group wake(ipv6 ? 1 : 0);
        if (ipv6) {
            co::go([ip, port, wake] {
                co::tcp_client trigger(ip, port);
                trigger.connect(local::ms);
                trigger.close();
                wake.done();
            });
        }
        server.stop();
        wake.wait();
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

TEST_CASE("[contract][tcp] IPv4 clients finish before native stop") { exercise("127.0.0.1", false); }
TEST_CASE("[characterization][tcp] IPv6 clients finish with explicit wake") { exercise("::1", true); }
