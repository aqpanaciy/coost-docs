// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::binary[]
    const char bytes[] = {'B', '\0', 'C'};
    co::string text("A"), packet("A");
    text.append(bytes);
    packet.append(bytes, sizeof bytes);
    co::println(text, " size=", packet.size(), " C@", packet.find('C'));
    // end::binary[]
    return text == "AB" && packet.size() == 4 &&
           packet.compare("AB\0C", 4) == 0 ? 0 : 1;
}
