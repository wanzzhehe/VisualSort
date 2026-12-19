// Single test entry point for VisualSort.
// Test implementations live in module-specific directories (tests/sorting,
// tests/data, tests/scripting) and register themselves with the runner.
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "support/test_harness.h"

namespace vstest {

namespace {
std::vector<TestSuite>& Suites() {
    static std::vector<TestSuite> suites;
    return suites;
}
}  // namespace

void RegisterSuite(const char* name, TestFunction fn) {
    Suites().push_back(TestSuite{name, fn});
}

}  // namespace vstest

int main(int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";

    std::vector<vstest::TestSuite> suites = vstest::Suites();
    std::sort(suites.begin(), suites.end(), [](const vstest::TestSuite& a, const vstest::TestSuite& b) {
        return a.name < b.name;
    });

    std::cout << "VisualSort test suite";
    if (!filter.empty()) std::cout << " (filter: " << filter << ")";
    std::cout << "\n";

    int suitesRun = 0;
    int suitesFailed = 0;
    for (const vstest::TestSuite& suite : suites) {
        if (!filter.empty() && suite.name.find(filter) == std::string::npos) continue;
        ++suitesRun;
        std::cout << "\n[" << suite.name << "]\n";

        const int checksBefore = vstest::checks;
        const int failuresBefore = vstest::failures;
        if (suite.run) suite.run();
        const int suiteChecks = vstest::checks - checksBefore;
        const int suiteFailures = vstest::failures - failuresBefore;
        if (suiteFailures > 0) ++suitesFailed;
        std::cout << "  " << (suiteFailures == 0 ? "PASS" : "FAIL") << " " << suite.name << ": "
                  << (suiteChecks - suiteFailures) << " / " << suiteChecks << " checks passed\n";
    }

    if (suitesRun == 0) {
        std::cerr << "\nNo test suites matched the filter.\n";
        return 2;
    }

    std::cout << "\n============================================================\n";
    std::cout << (vstest::failures == 0 ? "PASS" : "FAIL") << " VisualSort tests: "
              << (vstest::checks - vstest::failures) << " / " << vstest::checks << " checks passed in "
              << suitesRun << " suite" << (suitesRun == 1 ? "" : "s") << " ("
              << (suitesRun - suitesFailed) << " passed, " << suitesFailed << " failed)\n";
    return vstest::failures == 0 ? 0 : 1;
}
