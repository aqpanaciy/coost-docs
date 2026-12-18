// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::append[]
    co::string message("Hello");
    message.append(", coost!");
    co::println(message);
    // end::append[]
    // tag::repeat[]
    co::string id("id");
    id.append(3, '0').append('7');
    // end::repeat[]
    return message == "Hello, coost!" && id == "id0007" ? 0 : 1;
}
