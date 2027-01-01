#include "test_framework.hpp"

#include <cstdio>

int main() {
    const auto& tests = testfw::registry();
    int passed = 0;
    std::printf("Running %zu unit tests...\n", tests.size());
    for (const auto& t : tests) {
        const int before = testfw::failures();
        t.fn();
        if (testfw::failures() == before) {
            ++passed;
            std::printf("  [PASS] %s\n", t.name.c_str());
        } else {
            std::printf("  [FAIL] %s\n", t.name.c_str());
        }
    }
    std::printf("Summary: %d/%zu passed, %d assertion failures.\n",
                passed, tests.size(), testfw::failures());
    return testfw::failures() == 0 ? 0 : 1;
}
