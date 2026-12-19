#pragma once

#include <iostream>
#include <string>

namespace vstest {

inline int checks = 0;
inline int failures = 0;

using TestFunction = void (*)();

struct TestSuite {
    std::string name;
    TestFunction run = nullptr;
};

// Implemented once in tests/support/test_runner.cpp (the single test entry point).
void RegisterSuite(const char* name, TestFunction fn);

struct SuiteRegistrar {
    SuiteRegistrar(const char* name, TestFunction fn) { RegisterSuite(name, fn); }
};

inline void section(const char* name) {
    std::cout << "    - " << name << "\n";
}

inline void PrintFailure(const char* expr, const char* file, int line) {
    std::cerr << "      [FAIL] " << expr << "  (" << file << ":" << line << ")\n";
}

}  // namespace vstest

#define VSTEST_SUITE(suiteName, fnName)                                                  \
    static void fnName();                                                                \
    static ::vstest::SuiteRegistrar g_visualsortSuiteRegistrar_##fnName(suiteName, &fnName); \
    static void fnName()

#define VSTEST_SECTION(name) ::vstest::section(name)

#define VSTEST_CHECK(cond)                                                               \
    do {                                                                                 \
        ++::vstest::checks;                                                              \
        if (!(cond)) {                                                                   \
            ++::vstest::failures;                                                        \
            ::vstest::PrintFailure(#cond, __FILE__, __LINE__);                           \
        }                                                                                \
    } while (0)

#define VSTEST_CHECK_MSG(cond, msg)                                                      \
    do {                                                                                 \
        ++::vstest::checks;                                                              \
        if (!(cond)) {                                                                   \
            ++::vstest::failures;                                                        \
            ::vstest::PrintFailure(#cond, __FILE__, __LINE__);                           \
            std::cerr << "        " << msg << "\n";                                      \
        }                                                                                \
    } while (0)
