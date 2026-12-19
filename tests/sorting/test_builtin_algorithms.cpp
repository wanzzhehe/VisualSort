// Sorting module tests: all built-in C++ algorithms across sizes, distributions and ranges.
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "data/data_generator.h"
#include "sorting/sort_engine.h"
#include "support/test_harness.h"

using namespace vs;

namespace {

void VerifyRun(const std::string& label, const RunResult& run, const std::vector<int>& initial,
               int rangeL, int rangeR) {
    VSTEST_CHECK_MSG(run.ok, label + ": " + run.error);
    if (!run.ok) {
        std::cerr << "    " << label << " error: " << run.error << "\n";
        return;
    }
    VSTEST_CHECK(IsRangeSorted(run.finalData, rangeL, rangeR));
    for (int i = 0; i < static_cast<int>(initial.size()); ++i) {
        if (i < rangeL || i > rangeR) {
            VSTEST_CHECK(run.finalData[static_cast<std::size_t>(i)] == initial[static_cast<std::size_t>(i)]);
        }
    }

    std::vector<int> replay = initial;
    std::vector<unsigned char> marks(initial.size(), 0);
    SortStats stats;
    bool indexesInRange = true;
    for (const Step& step : run.steps) {
        if (step.type == StepType::CompareValues) continue;
        indexesInRange = indexesInRange && step.i >= rangeL && step.i <= rangeR;
        if (step.j != kNoStepIndex) indexesInRange = indexesInRange && step.j >= rangeL && step.j <= rangeR;
        ApplyStep(step, replay, &marks, stats);
    }
    VSTEST_CHECK_MSG(indexesInRange, label + ": step index escaped the sorting range");
    VSTEST_CHECK_MSG(replay == run.finalData, label + ": replay differs from finalData");
    VSTEST_CHECK(stats.compares >= 0 && stats.accesses >= 0 && stats.assignments >= 0 && stats.swaps >= 0);
    if (rangeL == rangeR) VSTEST_CHECK(run.steps.empty());
}

void TestBuiltinsAcrossInputs() {
    VSTEST_SECTION("All built-ins over sizes, distributions and single-element ranges");
    std::mt19937 rng(777);
    for (int b = 0; b < kBuiltinCount; ++b) {
        const auto algorithm = static_cast<BuiltinAlgorithm>(b);
        for (int n : {8, 37, 96}) {
            for (int d = 0; d < kDistributionCount; ++d) {
                DataConfig cfg;
                cfg.size = n;
                cfg.distribution = static_cast<Distribution>(d);
                auto data = GenerateData(cfg, rng);
                VerifyRun(std::string("builtin ") + std::to_string(b) + " n=" + std::to_string(n) +
                              " d=" + std::to_string(d),
                          RunBuiltin(algorithm, data, 0, n - 1), data, 0, n - 1);
            }
        }
        DataConfig cfg;
        cfg.size = 40;
        cfg.distribution = Distribution::Random;
        auto data = GenerateData(cfg, rng);
        VerifyRun("subrange builtin " + std::to_string(b), RunBuiltin(algorithm, data, 7, 27), data, 7, 27);
        VerifyRun("single element builtin " + std::to_string(b), RunBuiltin(algorithm, data, 13, 13),
                  data, 13, 13);
    }
}

void TestCountingSortSemantics() {
    VSTEST_SECTION("Counting sort uses comparisons only for min/max detection");
    std::mt19937 rng(2024);
    DataConfig cfg;
    cfg.size = 30;
    auto data = GenerateData(cfg, rng);
    auto run = RunBuiltin(BuiltinAlgorithm::Counting, data, 0, 29);
    VSTEST_CHECK(run.ok && !run.steps.empty());
    std::vector<int> replay = data;
    SortStats stats;
    for (const Step& step : run.steps) ApplyStep(step, replay, nullptr, stats);
    VSTEST_CHECK(stats.compares <= 2 * 29);
    VSTEST_CHECK(stats.assignments == 30);
}

void TestMaxSize() {
    VSTEST_SECTION("Built-in algorithms support the maximum data size of 1000");
    VSTEST_CHECK(kMaxSize == 1000);
    std::mt19937 rng(1000);
    DataConfig cfg;
    cfg.size = kMaxSize;
    cfg.distribution = Distribution::Random;
    const auto data = GenerateData(cfg, rng);
    VSTEST_CHECK(static_cast<int>(data.size()) == kMaxSize);
    const RunResult run = RunBuiltin(BuiltinAlgorithm::Selection, data, 0, kMaxSize - 1);
    VSTEST_CHECK_MSG(run.ok, run.error);
    if (run.ok) {
        VSTEST_CHECK(run.steps.size() <= kDefaultMaxSteps);
        VSTEST_CHECK(run.steps.size() > 400000);  // exceeds the previous 400k step cap
        VerifyRun("selection n=1000", run, data, 0, kMaxSize - 1);
    }
}

void TestStepLimit() {
    VSTEST_SECTION("Built-in step limit");
    std::mt19937 rng(11);
    DataConfig cfg;
    cfg.size = 30;
    auto data = GenerateData(cfg, rng);
    auto limited = RunBuiltin(BuiltinAlgorithm::Bubble, data, 0, 29, 10);
    VSTEST_CHECK(!limited.ok);
    VSTEST_CHECK(limited.limitHit);
    VSTEST_CHECK(!limited.error.empty());
}

}  // namespace

VSTEST_SUITE("sorting.builtin_algorithms", RunSortingBuiltinAlgorithmsSuite) {
    TestBuiltinsAcrossInputs();
    TestCountingSortSemantics();
    TestMaxSize();
    TestStepLimit();
}
