// Data module tests: built-in distributions and configuration edge cases.
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

#include "config.h"
#include "data/data_generator.h"
#include "sorting/sort_engine.h"
#include "support/test_harness.h"

using namespace vs;

namespace {

void TestBuiltinDistributions() {
    VSTEST_SECTION("All built-in distributions respect size and value range");
    std::mt19937 rng(12345);
    const int sizes[] = {kMinSize, std::min(33, kMaxSize), std::min(200, kMaxSize), kMaxSize};
    for (int d = 0; d < kDistributionCount; ++d) {
        for (int n : sizes) {
            DataConfig cfg;
            cfg.size = n;
            cfg.valueMin = 10;
            cfg.valueMax = 990;
            cfg.distribution = static_cast<Distribution>(d);
            const std::vector<int> data = GenerateData(cfg, rng);
            VSTEST_CHECK(static_cast<int>(data.size()) == n);
            bool inRange = true;
            for (int v : data) inRange = inRange && v >= cfg.valueMin && v <= cfg.valueMax;
            VSTEST_CHECK(inRange);
        }
        VSTEST_CHECK(DistributionName(static_cast<Distribution>(d)) != nullptr);
    }
    VSTEST_CHECK(kDistributionCount == 8);
    VSTEST_CHECK(kMaxSize == VISUALSORT_CONFIG_MAX_DATA_SIZE);
    {
        DataConfig oversized;
        oversized.size = kMaxSize + 5000;
        const auto clamped = GenerateData(oversized, rng);
        VSTEST_CHECK(static_cast<int>(clamped.size()) == kMaxSize);
    }
    VSTEST_CHECK(std::wstring(DistributionName(Distribution::CustomJavaScript)) == L"自定义 JS 生成器");
}

void TestDeterministicDistributions() {
    VSTEST_SECTION("Sorted, reversed and organ-pipe shapes");
    std::mt19937 rng(99);
    DataConfig cfg;
    cfg.size = 32;

    cfg.distribution = Distribution::Sorted;
    auto sorted = GenerateData(cfg, rng);
    VSTEST_CHECK(IsRangeSorted(sorted, 0, 31));
    VSTEST_CHECK(sorted.front() == cfg.valueMin && sorted.back() == cfg.valueMax);

    cfg.distribution = Distribution::Reversed;
    auto reversed = GenerateData(cfg, rng);
    VSTEST_CHECK(std::is_sorted(reversed.rbegin(), reversed.rend()));
    VSTEST_CHECK(!IsRangeSorted(reversed, 0, 31));
    VSTEST_CHECK(reversed.front() == cfg.valueMax && reversed.back() == cfg.valueMin);

    cfg.distribution = Distribution::OrganPipe;
    auto pipe = GenerateData(cfg, rng);
    bool risesThenFalls = IsRangeSorted(pipe, 0, 15);
    for (int i = 17; i < 32; ++i) risesThenFalls = risesThenFalls && pipe[static_cast<std::size_t>(i - 1)] >= pipe[static_cast<std::size_t>(i)];
    VSTEST_CHECK(risesThenFalls);
    VSTEST_CHECK(pipe.front() == cfg.valueMin && pipe.back() == cfg.valueMin);
}

void TestEdgeCases() {
    VSTEST_SECTION("Flat value range and custom distribution guard");
    std::mt19937 rng(7);
    DataConfig cfg;
    cfg.size = 24;
    cfg.valueMin = cfg.valueMax = 42;
    for (int d = 0; d < kDistributionCount; ++d) {
        cfg.distribution = static_cast<Distribution>(d);
        const auto flat = GenerateData(cfg, rng);
        bool all42 = flat.size() == 24;
        for (int v : flat) all42 = all42 && v == 42;
        VSTEST_CHECK_MSG(all42, "distribution index " << d);
    }

    cfg.distribution = Distribution::CustomJavaScript;
    bool threw = false;
    try {
        (void)GenerateData(cfg, rng);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    VSTEST_CHECK(threw);
}

}  // namespace

VSTEST_SUITE("data.distributions", RunDataDistributionsSuite) {
    TestBuiltinDistributions();
    TestDeterministicDistributions();
    TestEdgeCases();
}
