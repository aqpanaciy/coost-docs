// SPDX-License-Identifier: MIT
#include "co/string.h"

// The caller compares this address with the one in its own translation unit.
namespace strings_test {
const size_t* missing_position() {
    return &co::string::npos;
}
}
