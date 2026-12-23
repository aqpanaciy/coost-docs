// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include "local.h"
#include <string>
#include <cerrno>
#include <cstring>
#include <memory>
#include <type_traits>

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

#ifndef _WIN32
#include <netinet/tcp.h>
#include <fcntl.h>
#include <poll.h>
#endif

namespace {
#ifdef _WIN32
constexpr int socket_error = SOCKET_ERROR, would_block = WSAEWOULDBLOCK, reset = WSAECONNRESET;
int last_error() { return ::WSAGetLastError(); }
int buffer_size(int n) { return n; }
#else
constexpr int socket_error = -1, would_block = EWOULDBLOCK, reset = ECONNRESET;
int last_error() { return errno; }
// Linux accounts for bookkeeping by doubling SO_SNDBUF and SO_RCVBUF.
int buffer_size(int n) { return 2 * n; }
#endif

int option(sock_t fd, int level, int name) {
    int value = 0;
#ifdef _WIN32
    int size = sizeof value;
#else
    socklen_t size = sizeof value;
#endif
    if (::getsockopt(fd, level, name, reinterpret_cast<char*>(&value), &size)) return -1;
    if (level == SOL_SOCKET && (name == SO_SNDBUF || name == SO_RCVBUF))
        return size == sizeof value ? value : -1;
    // Winsock can return a single byte for a Boolean option.
    if (size != 1 && size != sizeof value) return -1;
    return value != 0;
}

bool make_nonblocking(sock_t fd) {
#ifdef _WIN32
    const DWORD timeout = local::ms;
#else
    const timeval timeout{1, 500000};
#endif
    if (::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                     reinterpret_cast<const char*>(&timeout), sizeof timeout)) return false;
    co::set_nonblock(fd);
#ifndef _WIN32
    const int flags = ::fcntl(fd, F_GETFL);
    if (flags < 0 || !(flags & O_NONBLOCK)) return false;
#endif
    return true;
}

bool readable(sock_t fd) {
#ifdef _WIN32
    fd_set input;
    FD_ZERO(&input);
    FD_SET(fd, &input);
    timeval limit{1, 500000};
    return ::select(0, &input, nullptr, nullptr, &limit) == 1;
#else
    pollfd input{fd, POLLIN, 0};
    return ::poll(&input, 1, local::ms) == 1 && (input.revents & (POLLIN | POLLERR | POLLHUP));
#endif
}
}

TEST_CASE("[characterization][sockets] address insertion appends numeric endpoints in dd7760f") {
    REQUIRE(local::init());
    co::sockaddr empty;
    co::string text("peer=");
    CHECK_FALSE(empty.valid());
    text << empty;
    CHECK(text == "peer=");
    co::sockaddr v4("127.0.0.1", 3210), v6("::1", 4321);
    REQUIRE(v4.valid());
    REQUIRE(v6.valid());
    CHECK(v4.af() == AF_INET);
    CHECK(v6.af() == AF_INET6);
    text << v4;
    CHECK(text == "peer=127.0.0.1:3210");
    co::string other("peer=");
    other << v6;
    CHECK(other == "peer=::1:4321");
}

TEST_CASE("[contract][sockets] read and write events have distinct bit values") {
    constexpr co::ev_t read_event = co::ev_read;
    constexpr co::ev_t write_event = co::ev_write;
    static_assert(read_event == 1);
    static_assert(write_event == 2);
    CHECK((read_event & write_event) == 0);
}

TEST_CASE("[contract][sockets] listener reports the client endpoint and respects an exclusive bind") {
    REQUIRE(local::init());
    Socket reserved(co::tcp_socket());
    REQUIRE(reserved.fd != local::invalid);
#ifdef _WIN32
    const int on = 1;
    REQUIRE(::setsockopt(reserved.fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                         reinterpret_cast<const char*>(&on), sizeof on) == 0);
#else
    // A socket without SO_REUSEADDR reserves the local address on Linux.
    REQUIRE(option(reserved.fd, SOL_SOCKET, SO_REUSEADDR) == 0);
#endif
    REQUIRE(reserved.bind_here());
    auto port = local::bound_port(reserved.fd);
    REQUIRE(port != 0);
    Socket clash(co::tcp_server_socket(local::host, port));
    CHECK(clash.fd == local::invalid);
    CHECK_FALSE(co::peeraddr(reserved.fd).valid());

    std::string expected, actual;
    REQUIRE(local::run([&] {
        Socket listener(co::tcp_server_socket(local::host, 0, 2));
        if (listener.fd == local::invalid) return false;
        const auto assigned = local::bound_port(listener.fd);
        Socket client(co::tcp_socket());
        if (!assigned || client.fd == local::invalid ||
            co::connect(client.fd, co::sockaddr(local::host, assigned), local::ms)) return false;
        Socket accepted(co::accept(listener.fd));
        if (accepted.fd == local::invalid) return false;
        const auto peer = co::peeraddr(accepted.fd);
        const auto source = local::bound_port(client.fd);
        if (!peer.valid() || peer.af() != AF_INET || !source) return false;
        expected = std::string(local::host) + ":" + std::to_string(source);
        actual = co::string().cat(peer).c_str();
        return true;
    }));
    CHECK(actual == expected);
}

TEST_CASE("[contract][sockets] native socket options reflect each TCP setter") {
    REQUIRE(local::init());
    Socket socket(co::tcp_socket());
    REQUIRE(socket.fd != local::invalid);
    auto fd = socket.fd;
    CHECK(option(fd, SOL_SOCKET, SO_REUSEADDR) == 0);
    co::set_reuseaddr(fd);
    CHECK(option(fd, SOL_SOCKET, SO_REUSEADDR) > 0);
    REQUIRE(socket.bind_here());
    CHECK(option(fd, IPPROTO_TCP, TCP_NODELAY) == 0);
    co::set_tcp_nodelay(fd);
    CHECK(option(fd, IPPROTO_TCP, TCP_NODELAY) > 0);
    CHECK(option(fd, SOL_SOCKET, SO_KEEPALIVE) == 0);
    co::set_tcp_keepalive(fd);
    CHECK(option(fd, SOL_SOCKET, SO_KEEPALIVE) > 0);
    const int original = option(fd, SOL_SOCKET, SO_RCVBUF);
    REQUIRE(original >= 0);
    for (int n : {16384, 32768}) {
        co::set_send_buffer_size(fd, n);
        CHECK(option(fd, SOL_SOCKET, SO_SNDBUF) == buffer_size(n));
        CHECK(option(fd, SOL_SOCKET, SO_RCVBUF) == original);
    }
    for (int n : {24576, 49152}) {
        co::set_recv_buffer_size(fd, n);
        CHECK(option(fd, SOL_SOCKET, SO_RCVBUF) == buffer_size(n));
        CHECK(option(fd, SOL_SOCKET, SO_SNDBUF) == buffer_size(32768));
    }
}

TEST_CASE("[contract][sockets] native blocking socket becomes nonblocking before delivery") {
    REQUIRE(local::init());
    int idle = 0, error = 0;
    char byte = 0;
    REQUIRE(local::run([&] {
        Socket listener(::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
        if (!listener.bind_here() || co::listen(listener.fd)) return false;
        Socket client(co::tcp_socket());
        co::sockaddr addr(local::host, local::bound_port(listener.fd));
        if (client.fd == local::invalid || co::connect(client.fd, addr, local::ms) ||
            !readable(listener.fd)) return false;
        Socket peer(::accept(listener.fd, nullptr, nullptr));
        if (peer.fd == local::invalid) return false;
        if (!make_nonblocking(peer.fd)) return false;
        idle = ::recv(peer.fd, &byte, 1, 0);
        error = last_error();
        return co::send(client.fd, "X", 1, local::ms) == 1 && readable(peer.fd) &&
               ::recv(peer.fd, &byte, 1, 0) == 1;
    }));
    CHECK(idle == socket_error);
    CHECK(error == would_block);
    CHECK(byte == 'X');
}

TEST_CASE("[contract][sockets] abortive close resets the peer with and without a delay") {
    REQUIRE(local::init());
    for (int delay : {0, 20}) {
        CAPTURE(delay);
        int status = -1, received = 0, error = 0;
        REQUIRE(local::run([&] {
            return stream([&](Socket& sender, sock_t peer) {
                status = co::reset_tcp_socket(sender.fd, delay);
                sender.fd = local::invalid;
                if (!readable(peer)) return false;
                char byte;
                received = ::recv(peer, &byte, 1, 0);
                error = last_error();
                return true;
            });
        }));
        CHECK(status == 0);
        CHECK(received == socket_error);
        CHECK(error == reset);
    }
}

namespace {
using Event = co::io_event;

bool wait_for_byte(sock_t fd, char expected) {
    {
        Event read(fd, co::ev_read);
        if (!read.wait(local::ms)) return false;
    }
    char byte = 0;
    return co::recv(fd, &byte, 1, local::ms) == 1 && byte == expected;
}

// local::init selects one scheduler. Only the reader can run until it yields.
template<class BeforeSend>
bool exchange_byte(sock_t sender, sock_t receiver, char value, BeforeSend before_send) {
    co::wait_group finished(1);
    auto sent = std::make_shared<int>(0);
    co::go([sender, value, finished, sent, before_send] {
        before_send();
        *sent = co::send(sender, &value, 1, local::ms);
        finished.done();
    });
    const bool received = wait_for_byte(receiver, value);
    finished.wait();
    return received && *sent == 1;
}

bool exchange_byte(sock_t sender, sock_t receiver, char value) {
    return exchange_byte(sender, receiver, value, [] {});
}
}

TEST_CASE("[contract][sockets] IO events own one nontransferable wait") {
    static_assert(sizeof(Event) > 0);
    static_assert(!std::is_copy_constructible_v<Event> && !std::is_copy_assignable_v<Event>);
    static_assert(!std::is_move_constructible_v<Event> && !std::is_move_assignable_v<Event>);
    static_assert(std::is_constructible_v<Event, sock_t, co::ev_t>);
    static_assert(std::is_same_v<decltype(&Event::wait), bool (Event::*)(uint32)>);
    REQUIRE(local::init());
    CHECK(local::run([] {
        return stream([](Socket& sender, sock_t peer) {
            if (!exchange_byte(sender.fd, peer, 'A')) return false;
            co::add_timer(30);
            co::yield();
            if (!co::timeout()) return false;
            return exchange_byte(sender.fd, peer, 'B');
        });
    }));
}

TEST_CASE("[characterization][sockets] idle event expires before a fresh TCP exchange in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] {
        if (!stream([](Socket&, sock_t peer) {
            Event read(peer, co::ev_read);
            return !read.wait(80) && co::error() == ETIMEDOUT;
        })) return false;
        return stream([](Socket& sender, sock_t peer) {
            return exchange_byte(sender.fd, peer, 'C');
        });
    }));
}

#ifdef __linux__
namespace {
enum class Removal { none, direction, descriptor };

bool epoll_read(Removal removal) {
    return stream([&](Socket& sender, sock_t peer) {
        co::add_io_event(peer, co::ev_read);
        if (removal == Removal::direction) co::del_io_event(peer, co::ev_read);
        if (removal == Removal::descriptor) co::del_io_event(peer);
        // A single scheduler runs the sender only after the reader yields.
        co::wait_group done(1);
        auto sent = std::make_shared<int>(0);
        co::go([fd = sender.fd, sent, done] {
            *sent = co::send(fd, "R", 1, local::ms);
            done.done();
        });
        const bool removed = removal != Removal::none;
        co::add_timer(removed ? 100 : local::ms);
        co::yield();
        const bool expired = co::timeout();
        if (!removed) co::del_io_event(peer);
        const bool sent_before_wake = *sent == 1;
        done.wait();
        if (expired != removed || !sent_before_wake) return false;
        if (removed) {
            // The first wait timed out. The data must still be queued.
            co::add_io_event(peer, co::ev_read);
            co::add_timer(local::ms);
            co::yield();
            const bool missed = co::timeout();
            co::del_io_event(peer);
            if (missed) return false;
        }
        char byte = 0;
        return ::recv(peer, &byte, 1, MSG_DONTWAIT) == 1 && byte == 'R';
    });
}
}

TEST_CASE("[characterization][sockets] epoll wakes the registered reader in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] { return epoll_read(Removal::none); }));
}

TEST_CASE("[characterization][sockets] epoll directional deletion leaves the byte queued in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] { return epoll_read(Removal::direction); }));
}

TEST_CASE("[characterization][sockets] epoll descriptor deletion leaves the byte queued in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] { return epoll_read(Removal::descriptor); }));
}

TEST_CASE("[characterization][sockets] epoll wakes a writable stream in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] {
        return stream([](Socket& sender, sock_t peer) {
            co::add_io_event(sender.fd, co::ev_write);
            co::add_timer(local::ms);
            co::yield();
            const bool expired = co::timeout();
            co::del_io_event(sender.fd, co::ev_write);
            char byte = 0;
            return !expired && ::send(sender.fd, "W", 1, MSG_DONTWAIT) == 1 &&
                   co::recv(peer, &byte, 1, local::ms) == 1 && byte == 'W';
        });
    }));
}
#endif

#ifdef _WIN32
TEST_CASE("[contract][sockets] IOCP event constructors support connect and datagram buffers") {
    static_assert(std::is_constructible_v<Event, sock_t>);
    static_assert(std::is_constructible_v<Event, sock_t, int>);
    static_assert(std::is_constructible_v<Event, sock_t, co::ev_t, const void*, int>);
    static_assert(std::is_constructible_v<Event, sock_t, co::ev_t, const void*, int, int>);
    // Only the public socket operations can supply the pending overlapped requests.
    REQUIRE(local::init());
    CHECK(local::run([] {
        return stream([](Socket& sender, sock_t peer) {
            return exchange_byte(sender.fd, peer, 'D');
        });
    }));
    CHECK(local::run([] { return datagrams(false); }));
}

TEST_CASE("[characterization][sockets] IOCP deletion calls leave a pending TCP read intact in da8f57a") {
    REQUIRE(local::init());
    CHECK(local::run([] {
        return stream([](Socket& sender, sock_t peer) {
            void (*add)(sock_t, co::ev_t) = co::add_io_event;
            add(peer, co::ev_read);
            for (bool all : {false, true}) {
                const char value = all ? 'F' : 'E';
                const auto remove = [peer, all] {
                    if (all) co::del_io_event(peer);
                    else co::del_io_event(peer, co::ev_read);
                };
                if (!exchange_byte(sender.fd, peer, value, remove)) return false;
            }
            return true;
        });
    }));
}
#endif
