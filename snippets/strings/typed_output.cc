// SPDX-License-Identifier: MIT
#include "co/print.h"

int main() {
    // tag::typed_output[]
    const unsigned char data[] = {65, 0, 66, 0};
    co::string line;
    line << data[0] << ':' << data << ':'
         << static_cast<unsigned short>(data[0]);
    co::println(line);
    // end::typed_output[]
    return line == "A:A:65" ? 0 : 1;
}
