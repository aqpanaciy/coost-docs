// SPDX-License-Identifier: MIT
#pragma once
#include "co/co.h"
#include "co/defer.h"
#include "co/flag.h"
#include "co/os.h"
#include "co/path.h"
#include "co/print.h"
#include "co/tcp.h"
#include <chrono>
#include <cstdlib>
#include <future>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

namespace local {
constexpr auto host = "127.0.0.1";
constexpr auto invalid = static_cast<sock_t>(-1);
constexpr int ms = 1500;

inline bool setup(int argc, char** argv) {
    auto logs = path::join(os::env("TEMP"), "coost-network");
    flag::set_value("log_dir", logs.c_str());
    flag::set_value("co_sched_num", "1");
    flag::parse(argc, argv);
    return co::sched_num() == 1;
}

inline bool init() {
    char name[] = "api_tests";
    char* args[] = {name, nullptr};
    return setup(1, args);
}

// Query the endpoint assigned by the OS, including the ephemeral port.
inline uint16 bound_port(sock_t fd) {
    sockaddr_storage addr{};
#ifdef _WIN32
    int n = sizeof addr;
#else
    socklen_t n = sizeof addr;
#endif
    if (::getsockname(fd, reinterpret_cast<::sockaddr*>(&addr), &n)) return 0;
    if (addr.ss_family == AF_INET6)
        return ntohs(reinterpret_cast<sockaddr_in6*>(&addr)->sin6_port);
    return ntohs(reinterpret_cast<sockaddr_in*>(&addr)->sin_port);
}

inline uint16 port(const char* ip = host) {
    co::sockaddr addr(ip, 0);
    auto fd = co::tcp_socket(addr.af());
    if (fd == invalid) return 0;
    defer(co::close(fd));
    return co::bind(fd, addr) == 0 ? bound_port(fd) : 0;
}

template<class F> bool run(F work) {
    std::promise<bool> done;
    auto answer = done.get_future();
    co::go([work, token = std::move(done)]() mutable { token.set_value(work()); });
    if (answer.wait_for(std::chrono::seconds(11)) != std::future_status::ready) {
        co::println("Network deadline exceeded");
        std::_Exit(124);
    }
    return answer.get();
}

inline bool drain(co::tcp_server& server) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (server.conn_num() != 0) {
        if (std::chrono::steady_clock::now() > limit) return false;
        co::sleep(1);
    }
    return true;
}
}
