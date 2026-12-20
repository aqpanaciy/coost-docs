// SPDX-License-Identifier: MIT
#include "co/mem.h"
#include "co/print.h"
#include <utility>

// tag::transfer-base[]
struct Job {
    virtual ~Job() = default;
    virtual int cost() const = 0;
};

struct CopyJob final : Job {
    int cost() const override { return 12; }
};

int main() {
    auto task = co::make_unique<CopyJob>();
    co::unique<Job> next(std::move(task));
    if (task || !next) return 1;

    auto item = co::make_shared<CopyJob>();
    co::shared<Job> reader(item);
    if (!item || reader.get() != item.get()) return 2;
    co::println("cost=", next->cost(), " owners=", reader.use_count());
    return next->cost() == 12 && reader.use_count() == 2 ? 0 : 3;
}
// end::transfer-base[]
