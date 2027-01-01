#pragma once

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace testfw {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) {
        registry().push_back(TestCase{name, std::move(fn)});
    }
};

inline int& failures() {
    static int count = 0;
    return count;
}

inline void recordFailure(const char* expr, const char* file, int line, const std::string& detail = "") {
    ++failures();
    std::fprintf(stderr, "  FAIL %s:%d: %s%s%s\n",
                 file, line, expr,
                 detail.empty() ? "" : " — ",
                 detail.c_str());
}

} // namespace testfw

#define TEST_CASE(name)                                                     \
    static void test_fn_##name();                                           \
    static ::testfw::Registrar test_reg_##name(#name, test_fn_##name);      \
    static void test_fn_##name()

#define EXPECT_TRUE(cond)                                                   \
    do {                                                                    \
        if (!(cond)) {                                                      \
            ::testfw::recordFailure(#cond, __FILE__, __LINE__);             \
        }                                                                   \
    } while (0)

#define EXPECT_FALSE(cond) EXPECT_TRUE(!(cond))

#define EXPECT_EQ(a, b)                                                     \
    do {                                                                    \
        const auto _va = (a);                                               \
        const auto _vb = (b);                                               \
        if (!(_va == _vb)) {                                                \
            ::testfw::recordFailure(#a " == " #b, __FILE__, __LINE__);      \
        }                                                                   \
    } while (0)
