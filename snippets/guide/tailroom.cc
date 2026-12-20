// SPDX-License-Identifier: MIT
#include "co/string.h"
#include "co/print.h"

int main() {
    // tag::tailroom[]
    co::string packet("id");
    const char field[] = {':', '\0', 'A'};
    packet.ensure(sizeof field);
    packet.append_nomchk(field, sizeof field);
    if (packet.size() != 5 || packet[3] != '\0') return 1;
    packet.push_back('!');
    if (packet.pop_back() != '!') return 2;
    co::println("bytes=", packet.size());
    // end::tailroom[]
}
