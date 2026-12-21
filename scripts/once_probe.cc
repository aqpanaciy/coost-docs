// SPDX-License-Identifier: MIT
// Use a short-lived process for each ownership check.
#include <co/closure.h>
#include <memory>
#include <string_view>

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string_view mode(argv[1]);
    if (mode != "call" && mode != "drop" && mode != "throw") return 2;

    std::weak_ptr<int> watch;
    int calls = 0;
    {
        auto token = std::make_shared<int>(7);
        watch = token;
        co::once_closure task([token, &calls, mode] {
            ++calls;
            if (mode == "throw") throw *token;
        });
        token.reset();
        if (watch.expired()) return 3;
        try {
            if (mode != "drop") task();
            if (mode == "throw") return 4;
        } catch (int value) {
            if (mode != "throw" || value != 7) return 5;
        }
    }
    if (calls != (mode == "drop" ? 0 : 1)) return 6;
    return watch.expired() ? 0 : 1;
}
