// SPDX-License-Identifier: MIT
#include "co/md5.h"
#include "co/sha256.h"
#include "co/murmur_hash.h"
#include "co/print.h"

int main() {
    // tag::digests[]
    const unsigned char data[] = {0, 255, 1};
    auto md5 = co::md5sum(data, sizeof data);
    auto sha = co::sha256sum(data, sizeof data);
    auto hash = co::murmur_hash(data, sizeof data);
    co::println(md5.size(), "/", sha.size(), " bytes=", sizeof hash);
    // end::digests[]
}
