// SPDX-License-Identifier: MIT
#include "co/fs.h"
#include "co/path.h"
#include "co/os.h"
#include "co/defer.h"
#include "co/print.h"

int main() {
    // tag::offset[]
    auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    auto dir = path::join(temp, co::string().cat("p-", os::pid()));
    if (fs::exists(dir) || !fs::mkdir(dir)) return 2;
    defer(fs::rm(dir));
    auto name = path::join(dir, "bytes");
    defer(fs::rm(name));
    fs::file f(name, 'w');
    if (!f || f.write("ABCD") != 4) return 3;
    f.close();
    if (!f.open(name, 'r') || !f.seek(1, fs::file::seek_beg))
        return 4;
    char buf[2];
    if (f.read(buf, sizeof buf) != 2) return 5;
    co::println("slice=", co::string(buf, sizeof buf));
    // end::offset[]
}
