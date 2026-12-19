// SPDX-License-Identifier: MIT
#include "local.h"

static bool exchange() {
    auto rx = co::udp_socket();
    if (rx == local::invalid) return false;
    defer(co::close(rx));
    auto tx = co::udp_socket();
    if (tx == local::invalid) return false;
    defer(co::close(tx));
    if (co::bind(rx, co::sockaddr(local::host, 0))) return false;
    // tag::packets[]
    co::sockaddr to("127.0.0.1", local::bound_port(rx));
    if (co::sendto(tx, "a\0b", 3, to, 1500) != 3) return false;
    if (co::sendto(tx, "!", 1, to, 1500) != 1) return false;
    char data[16];
    co::sockaddr from;
    int a = co::recvfrom(rx, data, sizeof data, from, 1500);
    if (a != 3 || data[1] != 0) return false;
    int b = co::recvfrom(rx, data, sizeof data, from, 1500);
    co::println("sizes=", a, "/", b);
    // end::packets[]
    return b == 1 && data[0] == '!';
}

int main(int argc, char** argv) {
    return local::setup(argc, argv) && local::run(exchange) ? 0 : 1;
}
