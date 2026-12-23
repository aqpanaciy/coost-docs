// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include <cstring>
#include <cerrno>
#include <array>
#include <cstdio>

namespace {
#ifdef _WIN32
constexpr int shutdown_write = SD_SEND;
#else
constexpr int shutdown_write = SHUT_WR;
#endif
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

namespace {
struct Endpoint {
    sock_t fd;
    explicit Endpoint(sock_t socket) : fd(socket) {}
    ~Endpoint() { if (fd != local::invalid) co::close(fd); }
    Endpoint(const Endpoint&) = delete;
};

bool token(co::tcp_client& client, sock_t peer, char marker) {
    char seen = 0;
    return client.send(&marker, 1, local::ms) == 1 &&
           co::recvn(peer, &seen, 1, local::ms) == 1 && seen == marker;
}
}

TEST_CASE("[contract][tcp] copying a connected client creates an independent session") {
    REQUIRE(local::init());
    bool separate = false, first = false, second = false, eof = false, retained = false;
    REQUIRE(local::run([&] {
        Endpoint listener(co::tcp_server_socket(local::host, 0));
        if (listener.fd == local::invalid) return false;
        co::tcp_client original(local::host, local::bound_port(listener.fd));
        if (!original.connect(local::ms)) return false;
        Endpoint a(co::accept(listener.fd));
        if (a.fd == local::invalid) return false;
        Endpoint b(local::invalid);
        {
            co::tcp_client copy(original);
            separate = !copy.connected() && original.connected();
            if (!separate || !copy.connect(local::ms)) return false;
            b.fd = co::accept(listener.fd);
            if (b.fd == local::invalid) return false;
            first = token(original, a.fd, 'A');
            second = token(copy, b.fd, 'B');
        }
        char byte;
        eof = co::recv(b.fd, &byte, 1, local::ms) == 0;
        retained = original.connected() && token(original, a.fd, 'C');
        return true;
    }));
    CHECK(separate);
    CHECK(first);
    CHECK(second);
    CHECK(eof);
    CHECK(retained);

    Endpoint reserved(co::tcp_socket());
    REQUIRE(reserved.fd != local::invalid);
    REQUIRE(co::bind(reserved.fd, co::sockaddr(local::host, 0)) == 0);
    const auto port = local::bound_port(reserved.fd);
    REQUIRE(port != 0);
    CHECK(local::run([port] {
        co::tcp_client refused(local::host, port);
        return !refused.connect(local::ms) && !refused.connected();
    }));
}

TEST_CASE("[characterization][tcp] recv distinguishes a short fragment timeout and EOF in dd7760f") {
    REQUIRE(local::init());
    int first = 0, idle = 0, error = 0, eof = -1;
    std::array<char, 8> bytes{};
    REQUIRE(local::run([&] {
        Endpoint listener(co::tcp_server_socket(local::host, 0));
        if (listener.fd == local::invalid) return false;
        co::tcp_client client(local::host, local::bound_port(listener.fd));
        if (!client.connect(local::ms)) return false;
        Endpoint peer(co::accept(listener.fd));
        if (peer.fd == local::invalid || co::send(peer.fd, "A\0B", 3, local::ms) != 3)
            return false;
        first = client.recv(bytes.data(), 8, local::ms);
        if (first < 1 || first > 3) return false;
        if (first < 3 && client.recvn(bytes.data() + first, 3 - first, local::ms) != 3 - first)
            return false;
        if (co::send(peer.fd, "CD", 2, local::ms) != 2 ||
            client.recvn(bytes.data() + 3, 2, local::ms) != 2) return false;
        idle = client.recv(bytes.data() + 5, 1, 80);
        error = co::error();
        if (::shutdown(peer.fd, shutdown_write)) return false;
        eof = client.recv(bytes.data() + 5, 1, local::ms);
        return true;
    }));
    CHECK(first > 0);
    CHECK(first <= 3);
    CHECK(std::memcmp(bytes.data(), "A\0BCD", 5) == 0);
    CHECK(idle == -1);
    CHECK(error == ETIMEDOUT);
    CHECK(eof == 0);
}

TEST_CASE("[contract][tcp] server retains a callback copied from a const lvalue") {
    REQUIRE(local::init());
    const auto port = local::port();
    REQUIRE(port != 0);
    int exchanges = 0;
    {
        co::tcp_server server(local::host, port);
        {
            const co::tcp_server::conn_cb_t callback = [&](sock_t fd) {
                Endpoint peer(fd);
                char value;
                if (co::recvn(fd, &value, 1, local::ms) == 1 &&
                    co::send(fd, &value, 1, local::ms) == 1) ++exchanges;
            };
            CHECK(&server.on_connection(callback) == &server);
        }
        server.start();
        const bool ok = local::run([&] {
            bool valid = true;
            for (char marker : {'X', 'Y'}) {
                co::tcp_client client(local::host, port);
                char reply = 0;
                if (!client.connect(local::ms) || client.send(&marker, 1, local::ms) != 1 ||
                    client.recvn(&reply, 1, local::ms) != 1 || reply != marker) valid = false;
            }
            if (!local::drain(server)) std::_Exit(125);
            server.stop();
            return valid;
        });
        CHECK(ok);
        CHECK(server.conn_num() == 0);
    }
    CHECK(exchanges == 2);
    CHECK(local::run([port] {
        co::tcp_client probe(local::host, port);
        return !probe.connect(500) && !probe.connected();
    }));
}
