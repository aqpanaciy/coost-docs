// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include "co/print.h"
#include <utility>

int main() {
    // tag::owners[]
    int* raw = co::_new<int>(7);
    const int saved = *raw;
    co::_delete(raw);

    auto first = co::make_unique<int>(saved);
    auto next = std::move(first);
    auto shared = co::make_shared<int>(*next);
    auto reader = shared;
    shared.reset();
    co::println("value=", *reader, " owners=", reader.use_count());
    // end::owners[]
    return !first && *reader == 7 && reader.use_count() == 1 ? 0 : 1;
}
