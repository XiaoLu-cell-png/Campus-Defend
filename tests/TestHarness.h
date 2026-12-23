// 极简测试辅助：不引入第三方测试框架，编译后直接跑并返回退出码。
#pragma once

#include <iostream>

namespace test {

inline int& failures() {
    static int value = 0;
    return value;
}

inline void report(bool ok, const char* expression, const char* file, int line) {
    if (ok) return;
    ++failures();
    std::cerr << "[FAIL] " << file << ':' << line << "  " << expression << '\n';
}

} // namespace test

#define TEST_CHECK(expression) \
    ::test::report(static_cast<bool>(expression), #expression, __FILE__, __LINE__)

#define TEST_CHECK_EQ(actual, expected) \
    ::test::report((actual) == (expected), #actual " == " #expected, __FILE__, __LINE__)

#define TEST_RUN(result) \
    do { \
        if (::test::failures() != 0) { \
            std::cerr << "FAILED: " << ::test::failures() << " check(s)\n"; \
            (result) = 1; \
        } else { \
            std::cout << "TESTS_OK\n"; \
            (result) = 0; \
        } \
    } while (false)
