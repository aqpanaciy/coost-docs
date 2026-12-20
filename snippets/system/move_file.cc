// SPDX-License-Identifier: MIT
#include "co/defer.h"
#include "co/fs.h"
#include "co/os.h"
#include "co/path.h"
#include "co/print.h"

int main() {
    const auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    const auto root = path::join(temp, co::string().cat("batch-", os::pid()));
    if (!fs::mkdir(root)) return 1;
    defer(fs::rm(root, true));
    const auto source = path::join(root, "pending.bin");
    fs::file out(source, 'w');
    if (!out || out.write("A\0B", 3) != 3) return 2;
    out.close();

    // tag::move_file[]
    const auto dir = path::join(root, "archive/day");
    const auto target = path::join(dir, "record.bin");
    if (!fs::mkdir(dir, true) || !fs::isdir(dir)) return 3;
    if (!fs::mv(source, target)) return 4;
    if (fs::exists(source) || !fs::exists(target)) return 5;
    const auto size = fs::fsize(target);
    const auto ticks = fs::mtime(target);
    if (size != 3 || ticks < 0) return 6;
    co::println("moved=", path::base(target), " bytes=", size);
    // end::move_file[]
}
