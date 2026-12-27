#pragma once

#include <cmath>
#include <cstddef>
#include <exception>
#include <functional>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

namespace scvi::test {

struct TestCase {
    const char* name;
    void (*run)();
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> tests;
    return tests;
}

class Registrar {
public:
    Registrar(const char* name, void (*run)())
    {
        registry().push_back({name, run});
    }
};

struct Counters {
    std::size_t checks{0};
    std::size_t failed_checks{0};
};

inline Counters& counters()
{
    static Counters value;
    return value;
}

inline void check(
    bool passed,
    const char* expression,
    const char* file,
    int line)
{
    auto& count = counters();
    ++count.checks;
    if (passed) {
        return;
    }

    ++count.failed_checks;
    std::cerr << file << ':' << line
              << ": check failed: " << expression << '\n';
}

inline void check_near(
    double actual,
    double expected,
    double tolerance,
    const char* expression,
    const char* file,
    int line)
{
    const bool passed =
        std::isfinite(actual) &&
        std::isfinite(expected) &&
        std::isfinite(tolerance) &&
        tolerance >= 0.0 &&
        std::fabs(actual - expected) <= tolerance;
    check(passed, expression, file, line);
}

template <typename Callable>
void check_throws(
    Callable&& callable,
    const char* expression,
    const char* file,
    int line)
{
    bool thrown = false;
    try {
        std::forward<Callable>(callable)();
    } catch (...) {
        thrown = true;
    }
    check(thrown, expression, file, line);
}

struct RunSummary {
    std::size_t tests{0};
    std::size_t failed_tests{0};
    std::size_t checks{0};
    std::size_t failed_checks{0};
};

inline int run_all()
{
    RunSummary summary{};
    const auto& tests = registry();

    for (const auto& test : tests) {
        ++summary.tests;
        const std::size_t failures_before = counters().failed_checks;

        try {
            test.run();
        } catch (const std::exception& error) {
            ++counters().failed_checks;
            ++counters().checks;
            std::cerr << "uncaught exception in " << test.name
                      << ": " << error.what() << '\n';
        } catch (...) {
            ++counters().failed_checks;
            ++counters().checks;
            std::cerr << "unknown exception in " << test.name << '\n';
        }

        if (counters().failed_checks != failures_before) {
            ++summary.failed_tests;
            std::cerr << "[FAIL] " << test.name << '\n';
        } else {
            std::cout << "[PASS] " << test.name << '\n';
        }
    }

    summary.checks = counters().checks;
    summary.failed_checks = counters().failed_checks;

    std::cout << "\nTest summary: "
              << (summary.tests - summary.failed_tests) << '/'
              << summary.tests << " tests passed; "
              << (summary.checks - summary.failed_checks) << '/'
              << summary.checks << " checks passed.\n";

    if (summary.tests == 0) {
        std::cerr << "No tests were registered.\n";
        return 2;
    }
    return summary.failed_tests == 0 ? 0 : 1;
}

} // namespace scvi::test

#define SCVI_TEST_CASE(name)                                                     \
    static void name();                                                         \
    static const ::scvi::test::Registrar scvi_test_registrar_##name{#name, &name}; \
    static void name()

#define SCVI_CHECK(expression)                                                   \
    ::scvi::test::check(                                                         \
        static_cast<bool>(expression), #expression, __FILE__, __LINE__)

#define SCVI_CHECK_NEAR(actual, expected, tolerance)                             \
    ::scvi::test::check_near(                                                    \
        static_cast<double>(actual),                                            \
        static_cast<double>(expected),                                           \
        static_cast<double>(tolerance),                                          \
        #actual " ~= " #expected, __FILE__, __LINE__)

#define SCVI_CHECK_THROWS(expression)                                            \
    ::scvi::test::check_throws(                                                  \
        [&]() { static_cast<void>(expression); },                               \
        "throws: " #expression, __FILE__, __LINE__)
