// SPDX-License-Identifier: MIT
#include "co/tcp.h"
#include "co/print.h"

int main() {
    // tag::endpoint[]
    co::sockaddr addr("127.0.0.1", 9000);
    co::tcp_client original("127.0.0.1", 9000);
    co::tcp_client another(original);
    if (!addr.valid() || another.connected()) return 1;
    co::println("valid=", addr.valid(),
                " connected=", another.connected());
    // end::endpoint[]
}
