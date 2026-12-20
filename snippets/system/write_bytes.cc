// SPDX-License-Identifier: MIT
#include "co/defer.h"
#include "co/fs.h"
#include "co/os.h"
#include "co/path.h"
#include "co/print.h"
#include <string>

int main() {
    const auto temp = os::env("TEMP");
    if (temp.empty()) return 1;
    const auto dir = path::join(temp, co::string().cat("write-", os::pid()));
    if (fs::exists(dir) || !fs::mkdir(dir)) return 1;
    defer(fs::rm(dir));
    const auto path = path::join(dir, "bytes.bin");
    defer(fs::rm(path));

    // tag::write_bytes[]
    fs::file out(path, 'w');
    if (!out) return 2;
    const char* data = "A\0B";
    const auto text = out.write(data);
    const auto owned = out.write(co::string(data, 3));
    const auto standard = out.write(std::string(data, 3));
    const auto byte = out.write('\0');
    out.close();

    if (text != 1 || owned != 3 || standard != 3 || byte != 1)
        return 3;
    const auto total = fs::fsize(path);
    if (total != 8) return 4;
    co::println("writes=", text, "/", owned, "/", standard,
                "/", byte, " bytes=", total);
    // end::write_bytes[]
}
