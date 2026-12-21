// SPDX-License-Identifier: MIT
#include "local.h"

static bool sessions() {
    auto listener = co::tcp_server_socket(local::host, 0);
    if (listener == local::invalid) return false;
    defer(co::close(listener));
    const auto port = local::bound_port(listener);
    if (!port) return false;
    // tag::sessions[]
    co::tcp_client first("127.0.0.1", port);
    if (!first.connect(1500)) return false;
    auto a = co::accept(listener);
    if (a == local::invalid) return false;
    defer(co::close(a));

    co::tcp_client copy(first);
    if (copy.connected() || !copy.connect(1500)) return false;
    auto b = co::accept(listener);
    if (b == local::invalid) return false;
    defer(co::close(b));

    first.close();
    char byte = 0;
    if (co::recv(a, &byte, 1, 1500) != 0) return false;
    if (co::send(b, "B", 1, 1500) != 1) return false;
    if (copy.recv(&byte, 1, 1500) != 1 || byte != 'B') return false;
    co::println("first=closed copy=", byte);
    // end::sessions[]
    return true;
}

int main(int argc, char** argv) {
    return local::setup(argc, argv) && local::run(sessions) ? 0 : 1;
}
