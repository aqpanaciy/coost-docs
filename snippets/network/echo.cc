// SPDX-License-Identifier: MIT
#include "local.h"
#include <cstring>

static void echo(sock_t fd) {
    defer(co::close(fd));
    char byte;
    while (co::recv(fd, &byte, 1, local::ms) == 1) {
        if (co::send(fd, &byte, 1, local::ms) != 1) return;
    }
}

int main(int argc, char** argv) {
    const bool native = argc == 2 && std::strcmp(argv[1], "native") == 0;
    if (!local::setup(argc, argv)) return 1;
    const auto port = local::port("::1");
    if (!port) return 2;
    co::tcp_server server("::1", port);
    server.on_connection(echo).start();
    return local::run([&] {
        co::tcp_client client("::1", port);
        char reply;
        const bool ok = client.connect(local::ms) &&
            client.send("X", 1, local::ms) == 1 &&
            client.recvn(&reply, 1, local::ms) == 1 && reply == 'X';
        client.close();
        if (!local::drain(server) || !ok) return false;
        if (native) co::println("echo=ok connections=0 before-stop port=", port);
        // tag::wake[]
        co::wait_group pending(native ? 0 : 1);
        if (!native) {
            co::go([port, pending] {
                co::tcp_client wake("::1", port);
                wake.connect(1500);
                wake.close();
                pending.done();
            });
        }
        server.stop();
        pending.wait();
        // end::wake[]
        co::println("echo=X stopped");
        return server.conn_num() == 0;
    }) ? 0 : 3;
}
