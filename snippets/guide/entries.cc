// SPDX-License-Identifier: MIT
#include "co/fs.h"
#include "co/os.h"
#include "co/path.h"
#include "co/defer.h"
#include "co/print.h"

int main() {
    // tag::entries[]
    auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    auto root = path::join(temp, co::string().cat("d-", os::pid()));
    if (fs::exists(root) || !fs::mkdir(root)) return 2;
    defer(fs::rm(root));
    auto child = path::join(root, "one");
    if (!fs::mkdir(child)) return 3;
    defer(fs::rm(child));
    fs::dir d;
    if (!d.open(root)) return 4;
    const auto names = d.all();
    if (names.size() != 1 || names.front() != "one") return 5;
    co::println("entries=", names.size());
    // end::entries[]
}
