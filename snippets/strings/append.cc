// SPDX-License-Identifier: MIT
#include "co/print.h"
#include "co/string.h"

int main() {
    // tag::append[]
    co::string message("Hello");
    message.append(", coost!");
    co::println(message);
    // end::append[]
    return message == "Hello, coost!" ? 0 : 1;
}
