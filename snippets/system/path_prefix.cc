// SPDX-License-Identifier: MIT
#include "co/path.h"
#include "co/print.h"

int main() {
    // tag::prefix[]
    constexpr char record[] = "cache//report.csv/extra.bin";
    constexpr size_t n = sizeof("cache//report.csv") - 1;
    auto parts = path::split(record, n);
    auto parent = path::dir(record, n);
    auto suffix = path::ext(record, n);
    co::println(parts.first, " | ", parent, " | ", suffix);
    // end::prefix[]
    return parts.first == "cache//" && parts.second == "report.csv" &&
           parent == "cache" && suffix == ".csv" ? 0 : 1;
}
