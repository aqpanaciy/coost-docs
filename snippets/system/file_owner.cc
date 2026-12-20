// SPDX-License-Identifier: MIT
#include "co/defer.h"
#include "co/fs.h"
#include "co/os.h"
#include "co/path.h"
#include "co/print.h"
#include <utility>

int main() {
    const auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    const auto root = path::join(temp, co::string().cat("scan-", os::pid()));
    if (!fs::mkdir(root)) return 1;
    defer(fs::rm(root, true));
    fs::file out(path::join(root, "item.bin"), 'w');
    if (!out || out.write("ABCD") != 4) return 2;
    out.close();

    // tag::file_owner[]
    fs::dir source;
    if (!source.open(root)) return 3;
    fs::dir folder(std::move(source));
    co::string name;
    for (auto it = folder.begin(); it != folder.end(); ++it) {
        if (!name.empty()) return 4;
        name = *it;
    }
    folder.close();
    if (name != "item.bin") return 4;

    fs::file input(path::join(root, name), 'r');
    if (!input || input.read(2) != "AB") return 5;
    fs::file owner(std::move(input));
    if (input || !owner) return 6;
    const auto tail = owner.read(2);
    if (tail != "CD") return 7;
    co::println("file=", name, " tail=", tail);
    // end::file_owner[]
}
