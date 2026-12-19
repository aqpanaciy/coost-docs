// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include <cerrno>
#include <cstring>

namespace {
struct Socket {
    sock_t fd;
    explicit Socket(sock_t f) : fd(f) {}
    Socket(const Socket&) = delete;
    ~Socket() { if (fd != local::invalid) co::close(fd); }
    bool bind_here() {
        return fd != local::invalid && co::bind(fd, co::sockaddr(local::host, 0)) == 0;
    }
};

template<class Check> bool stream(Check check) {
    Socket listener(co::tcp_socket());
    if (!listener.bind_here() || co::listen(listener.fd)) return false;
    co::sockaddr addr(local::host, local::bound_port(listener.fd));
    Socket sender(co::tcp_socket());
    if (sender.fd == local::invalid || co::connect(sender.fd, addr, local::ms)) return false;
    Socket receiver(co::accept(listener.fd));
    return receiver.fd != local::invalid && check(sender, receiver.fd);
}

bool datagrams(bool silent) {
    Socket a(co::udp_socket()), b(co::udp_socket());
    if (!a.bind_here() || !b.bind_here()) return false;
    const auto port = local::bound_port(a.fd);
    co::sockaddr destination(local::host, local::bound_port(b.fd));
    if (co::sendto(a.fd, "A\0B", 3, destination, local::ms) != 3) return false;
    if (co::sendto(a.fd, "CD", 2, destination, local::ms) != 2) return false;
    char data[20];
    co::sockaddr from;
    if (silent) {
        const int n = co::recvfrom(a.fd, data, sizeof data, from, 80);
        return n == -1 && co::error() == ETIMEDOUT;
    }
    const auto expected = co::string().cat("127.0.0.1:", port);
    bool first = false, second = false;
    for (int i = 0; i != 2; ++i) {
        const int n = co::recvfrom(b.fd, data, sizeof data, from, local::ms);
        if (!from.valid() || co::string().cat(from) != expected) return false;
        if (n == 3 && !std::memcmp(data, "A\0B", 3)) first = true;
        if (n == 2 && !std::memcmp(data, "CD", 2)) second = true;
    }
    return first && second;
}
}

TEST_CASE("[contract][sockets] fragmented frame preserves length bytes and EOF") {
    REQUIRE(local::init());
    REQUIRE(local::run([] {
        return stream([](Socket& sender, sock_t peer) {
            const unsigned char frame[] = {0, 0, 0, 5, 'p', 0, 'q', 'r', 's'};
            for (int i = 0; i < 9; i += 3)
                if (co::send(sender.fd, frame + i, 3, local::ms) != 3) return false;
            uint32 length = 0;
            if (co::recvn(peer, &length, 4, local::ms) != 4 || co::ntoh32(length) != 5) return false;
            char body[5];
            for (int pos = 0; pos < 5;) {
                int n = co::recv(peer, body + pos, pos == 4 ? 1 : 2, local::ms);
                if (n <= 0) return false;
                pos += n;
            }
            if (std::memcmp(body, frame + 4, 5)) return false;
            const auto closed = co::close(sender.fd);
            sender.fd = local::invalid;
            return !closed && co::recv(peer, body, 1, local::ms) == 0;
        });
    }));
}

TEST_CASE("[characterization][sockets] idle TCP read reports a timeout") {
    REQUIRE(local::init());
    CHECK(local::run([] {
        return stream([](Socket&, sock_t peer) {
            char byte;
            int n = co::recv(peer, &byte, 1, 80);
            return n == -1 && co::error() == ETIMEDOUT;
        });
    }));
}

TEST_CASE("[contract][sockets] UDP preserves boundaries and sender endpoint") {
    REQUIRE(local::init());
    CHECK(local::run([] { return datagrams(false); }));
}

TEST_CASE("[characterization][sockets] unanswered datagram expires") {
    REQUIRE(local::init());
    CHECK(local::run([] { return datagrams(true); }));
}
