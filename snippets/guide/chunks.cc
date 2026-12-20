// SPDX-License-Identifier: MIT
#include "co/sha256.h"
#include "co/print.h"

int main() {
    // tag::chunks[]
    co::sha256_ctx_t ctx{};
    co::sha256_init(&ctx);
    co::sha256_update(&ctx, "a", 1);
    co::sha256_update(&ctx, "bc", 2);
    uint8 bytes[32];
    co::sha256_final(&ctx, bytes);
    if (co::sha256digest("abc") !=
        co::string(bytes, sizeof bytes)) return 1;
    co::println("digest bytes=", sizeof bytes);
    // end::chunks[]
}
