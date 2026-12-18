// SPDX-License-Identifier: MIT
#include "co/fs.h"
#include "co/path.h"
#include "co/error.h"
#include "co/defer.h"
#include "co/os.h"
#include "co/print.h"

int main() {
    // tag::disk[]
    auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    auto name = path::join(temp, co::string().cat("s-", os::pid()));
    if (!fs::mkdir(name)) return 1;
    defer(fs::rm(name));
    auto file = path::join(name, "data.bin");
    fs::file out(file, 'w');
    if (!out) {
        const int code = co::error();
        co::println("open failed: ", code);
        return 2;
    }
    defer(out.close(); fs::rm(file));
    if (out.write("A\0B", 3) != 3) return 3;
    out.close();
    co::println("bytes=", fs::fsize(file));
    // end::disk[]
}
