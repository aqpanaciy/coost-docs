// SPDX-License-Identifier: MIT
#include "local.h"

namespace {
// tag::readiness[]
bool read_one(sock_t fd) {
    {
        co::io_event readable(fd, co::ev_read);
        if (!readable.wait(1500)) return false;
    }
    char byte = 0;
    return co::recv(fd, &byte, 1, 1500) == 1 && byte == 'A';
}
// end::readiness[]

bool exchange() {
    auto listener = co::tcp_server_socket(local::host, 0);
    if (listener == local::invalid) return false;
    defer(co::close(listener));
    const auto port = local::bound_port(listener);
    if (!port) return false;
    auto client = co::tcp_socket();
    if (client == local::invalid) return false;
    defer(co::close(client));
    if (co::connect(client, co::sockaddr(local::host, port), local::ms)) return false;
    auto peer = co::accept(listener);
    if (peer == local::invalid) return false;
    defer(co::close(peer));
    return co::send(client, "A", 1, local::ms) == 1 && read_one(peer);
}
}

int main(int argc, char** argv) {
    if (!local::setup(argc, argv) || !local::run(exchange)) return 1;
    co::println("received=A");
}
