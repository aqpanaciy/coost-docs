// SPDX-License-Identifier: MIT
#include "local.h"

static bool exchange() {
    auto listener = co::tcp_server_socket(local::host, 0);
    if (listener == local::invalid) return false;
    defer(co::close(listener));
    auto tx = co::tcp_socket();
    if (tx == local::invalid) return false;
    defer(co::close(tx));
    co::sockaddr to(local::host, local::bound_port(listener));
    if (co::connect(tx, to, local::ms)) return false;
    auto rx = co::accept(listener);
    if (rx == local::invalid) return false;
    defer(co::close(rx));
    // tag::frames[]
    uint32 wire = co::hton32(5);
    if (co::send(tx, &wire, 4, 1500) != 4) return false;
    if (co::send(tx, "he", 2, 1500) != 2) return false;
    if (co::send(tx, "llo", 3, 1500) != 3) return false;

    uint32 header;
    if (co::recvn(rx, &header, 4, 1500) != 4) return false;
    uint32 n = co::ntoh32(header);
    char body[64];
    if (!n || n > sizeof body) return false;
    if (co::recvn(rx, body, n, 1500) != int(n)) return false;
    co::println("frame=", co::string(body, n));
    // end::frames[]
    return co::string(body, n) == "hello";
}

int main(int argc, char** argv) {
    return local::setup(argc, argv) && local::run(exchange) ? 0 : 1;
}
