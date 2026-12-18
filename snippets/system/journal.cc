// SPDX-License-Identifier: MIT
#include "co/log.h"
#include "co/flag.h"
#include "co/assert.h"
#include <atomic>
#include <string>
#include "co/print.h"

int main(int argc, char** argv) {
    // tag::journal[]
    static std::atomic<bool> seen{false};
    log::set_write_cb([](const void* data, size_t n) {
        std::string text(static_cast<const char*>(data), n);
        if (text.find("batch-ready") != text.npos) seen = true;
    });
    flag::parse(argc, argv, true);
    FLG_min_log_level = 2;
    log::info("starting");
    log::warn("batch-ready");
    log::close();
    runtime_assert(seen.load(), "missing record");
    co::println("warning delivered");
    // end::journal[]
}
