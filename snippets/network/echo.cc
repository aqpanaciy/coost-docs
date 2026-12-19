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
    const char* mode = argc == 2 ? argv[1] : "v6";
    const bool any = !std::strcmp(mode, "any4") || !std::strcmp(mode, "any6");
    const bool v4 = !std::strcmp(mode, "v4") || !std::strcmp(mode, "any4");
    const char* peer = v4 ? "127.0.0.1" : "::1";
    const char* bind_ip = any ? (v4 ? "0.0.0.0" : "::") : peer;
    if (!local::setup(argc, argv)) return 1;
    const auto port = local::port(bind_ip);
    if (!port) return 2;
    co::tcp_server server(bind_ip, port);
    server.on_connection([any](sock_t fd) {
        if (any) co::close(fd);
        else echo(fd);
    }).start();
    return local::run([&] {
        co::tcp_client client(peer, port);
        char reply;
        const bool ok = client.connect(local::ms) && (any
            ? client.recv(&reply, 1, local::ms) == 0
            : client.send("X", 1, local::ms) == 1 &&
              client.recvn(&reply, 1, local::ms) == 1 && reply == 'X');
        // tag::stop[]
        client.close();
        if (!local::drain(server) || !ok) return false;
        if (argc == 2) co::println("before-stop bind=", bind_ip, " port=", port);
        server.stop();
        // end::stop[]
        co::println(any ? "EOF stopped" : "echo=X stopped");
        return server.conn_num() == 0;
    }) ? 0 : 3;
}
