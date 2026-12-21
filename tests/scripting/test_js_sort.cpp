// Scripting module tests: QuickJS sorting runner, presets and SortArray API.
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "data/data_generator.h"
#include "javascript/js_presets.h"
#include "javascript/js_sort.h"
#include "support/test_harness.h"

using namespace vs;

namespace {

void VerifySortRun(const std::string& label, const RunResult& run, const std::vector<int>& initial,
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
    SortStats stats;
    bool indexesInRange = true;
    for (const Step& step : run.steps) {
        if (step.type == StepType::CompareValues || step.type == StepType::DebugPause) continue;
        indexesInRange = indexesInRange && step.i >= rangeL && step.i <= rangeR;
        if (step.j != kNoStepIndex) indexesInRange = indexesInRange && step.j >= rangeL && step.j <= rangeR;
        ApplyStep(step, replay, stats);
    }
    VSTEST_CHECK_MSG(indexesInRange, label + ": step index escaped the sorting range");
    VSTEST_CHECK_MSG(replay == run.finalData, label + ": replay differs from finalData");
    if (rangeL == rangeR) VSTEST_CHECK(run.steps.empty());
}

void TestSortPresets() {
    VSTEST_SECTION("All JS sort presets over sizes, distributions and ranges");
    std::mt19937 rng(4242);
    for (int p = 0; p < JsSortPresetCount(); ++p) {
        const JsPreset& preset = GetJsSortPreset(p);
        for (int n : {8, 33}) {
            for (int d = 0; d < kDistributionCount; ++d) {
                DataConfig cfg;
                cfg.size = n;
                cfg.distribution = static_cast<Distribution>(d);
                auto data = GenerateData(cfg, rng);
                VerifySortRun("js sort preset " + std::to_string(p) + " n=" + std::to_string(n) +
                                  " d=" + std::to_string(d),
                              RunJavaScriptSort(preset.code, data, 0, n - 1), data, 0, n - 1);
            }
        }
        DataConfig cfg;
        cfg.size = 46;
        auto data = GenerateData(cfg, rng);
        VerifySortRun("js sort preset subrange " + std::to_string(p),
                      RunJavaScriptSort(preset.code, data, 5, 31), data, 5, 31);
    }

    // The CompareValue-based insertion preset must actually emit CompareValue steps.
    DataConfig cfg;
    cfg.size = 32;
    cfg.distribution = Distribution::Random;
    auto data = GenerateData(cfg, rng);
    const RunResult insertion = RunJavaScriptSort(GetJsSortPreset(2).code, data, 0, 31);
    VerifySortRun("CompareValue insertion preset", insertion, data, 0, 31);
    VSTEST_CHECK(insertion.ok);
    if (insertion.ok) {
        bool hasCompareValue = false;
        for (const Step& s : insertion.steps) hasCompareValue = hasCompareValue || s.type == StepType::CompareValue;
        VSTEST_CHECK(hasCompareValue);
    }

    // Worst-case recursion depth for the recursive QuickJS quick-sort preset.
    for (Distribution d : {Distribution::Sorted, Distribution::Reversed}) {
        DataConfig big;
        big.size = 200;
        big.distribution = d;
        auto bigData = GenerateData(big, rng);
        VerifySortRun("js quicksort n=200 dist=" + std::to_string(static_cast<int>(d)),
                      RunJavaScriptSort(GetJsSortPreset(0).code, bigData, 0, 199), bigData, 0, 199);
    }
}

void TestApiCounters() {
    VSTEST_SECTION("SortArray API return values and counter semantics (including CompareValue)");
    const std::vector<int> data = {5, 9, 2, 7, 4, 1, 8, 3};

    // compare(0,1)=1 access*2 + compare*1; CompareValue(2,3.5)=-1 access*1 + compare*1;
    // swap(0,1) swap*1 access*2 assign*2; get(2) access*1; set(2,77) assign*1.
    const std::string counterScript = R"JS(
        function sort(a) {
          a.compare(0, 1);
          a.CompareValue(2, 3.5);
          a.swap(0, 1);
          a.get(2);
          a.set(2, 77);
        }
    )JS";
    auto counters = RunJavaScriptSort(counterScript, data, 0, 7);
    VSTEST_CHECK_MSG(counters.ok, counters.error);
    std::vector<int> replay = data;
    SortStats stats;
    for (const Step& s : counters.steps) ApplyStep(s, replay, stats);
    VSTEST_CHECK(stats.compares == 2);
    VSTEST_CHECK(stats.accesses == 6);
    VSTEST_CHECK(stats.assignments == 3);
    VSTEST_CHECK(stats.swaps == 1);
    VSTEST_CHECK((replay == std::vector<int>{9, 5, 77, 7, 4, 1, 8, 3}));

    // Return values and the lowercase alias are verified by throwing on mismatch.
    const std::string compareValueScript = R"JS(
        function sort(a) {
          if (a.CompareValue(0, 5) !== 0) throw new Error("equal failed");
          if (a.CompareValue(0, 5.5) !== -1) throw new Error("less-than-double failed");
          if (a.CompareValue(0, 4.5) !== 1) throw new Error("greater-than-double failed");
          if (a.CompareValue(1, 9) !== 0) throw new Error("second item failed");
          if (a.compareValue(2, 1) !== 1) throw new Error("lowercase alias failed");
          if (a.CompareValue(2, 3) !== -1) throw new Error("lowercase-like value failed");
        }
    )JS";
    auto compareValue = RunJavaScriptSort(compareValueScript, data, 0, 7);
    VSTEST_CHECK_MSG(compareValue.ok, compareValue.error);
    std::vector<int> untouched = data;
    SortStats cvStats;
    for (const Step& s : compareValue.steps) ApplyStep(s, untouched, cvStats);
    VSTEST_CHECK(cvStats.compares == 6);
    VSTEST_CHECK(cvStats.accesses == 6);
    VSTEST_CHECK(cvStats.assignments == 0);
    VSTEST_CHECK(untouched == data);

    // CompareValue inside a range maps local indices to the sorted subrange.
    const std::string rangeScript = R"JS(
        function sort(a) {
          for (let i = 0; i < a.length; i++) {
            if (a.CompareValue(i, 9999) >= 0) throw new Error("range value unexpected");
          }
          for (let i = 0; i < a.length; i++) {
            for (let j = 0; j + 1 < a.length - i; j++) {
              if (a.compare(j, j + 1) > 0) a.swap(j, j + 1);
            }
          }
        }
    )JS";
    VerifySortRun("CompareValue inside subrange", RunJavaScriptSort(rangeScript, data, 2, 6), data, 2, 6);

    // Classic shift-based insertion sort using get / CompareValue / set.
    const std::string insertionScript = R"JS(
        function sort(a) {
          for (let i = 1; i < a.length; i++) {
            const key = a.get(i);
            let j = i - 1;
            while (j >= 0 && a.CompareValue(j, key) > 0) {
              a.set(j + 1, a.get(j));
              j--;
            }
            a.set(j + 1, key);
          }
        }
    )JS";
    std::mt19937 rng(31);
    for (int d = 0; d < kDistributionCount; ++d) {
        DataConfig cfg;
        cfg.size = 40;
        cfg.distribution = static_cast<Distribution>(d);
        auto sample = GenerateData(cfg, rng);
        VerifySortRun("CompareValue insertion d=" + std::to_string(d),
                      RunJavaScriptSort(insertionScript, sample, 0, 39), sample, 0, 39);
    }
}

void TestJsLanguageFeatures() {
    VSTEST_SECTION("JavaScript language features supported by QuickJS");
    const std::vector<int> data = {5, 9, 2, 7, 4, 1, 8, 3};

    const std::string arrow = R"JS(
        const sort = (a) => {
          for (let i = 0; i < a.length; i++) {
            for (let j = 0; j + 1 < a.length - i; j++) {
              if (a.compare(j, j + 1) > 0) a.swap(j, j + 1);
            }
          }
        };
    )JS";
    VerifySortRun("global lexical const sort", RunJavaScriptSort(arrow, data, 0, 7), data, 0, 7);

    auto empty = RunJavaScriptSort("function sort(a) {}", data, 0, 7);
    VSTEST_CHECK(empty.ok);
    VSTEST_CHECK(empty.steps.empty());

    auto unsorted = RunJavaScriptSort("function sort(a) { a.get(0); }", data, 0, 7);
    VSTEST_CHECK(unsorted.ok);
    VSTEST_CHECK(!IsRangeSorted(unsorted.finalData, 0, 7));

    auto oob = RunJavaScriptSort("function sort(a) { a.get(a.length); }", data, 0, 7);
    VSTEST_CHECK(!oob.ok);
    VSTEST_CHECK(oob.error.find("下标越界") != std::string::npos);

    auto badSet = RunJavaScriptSort("function sort(a) { a.set(0, -5); }", data, 0, 7);
    VSTEST_CHECK(!badSet.ok);

    auto maxSet = RunJavaScriptSort("function sort(a) { a.set(0, 65535); }", data, 0, 7);
    VSTEST_CHECK_MSG(maxSet.ok, maxSet.error);
    if (maxSet.ok) {
        VSTEST_CHECK(maxSet.finalData[0] == kMaxStepValue);
        VSTEST_CHECK(maxSet.steps.size() == 1);
        if (!maxSet.steps.empty()) VSTEST_CHECK(maxSet.steps[0].value == kMaxStepValue);
    }
    auto overSet = RunJavaScriptSort("function sort(a) { a.set(0, 65536); }", data, 0, 7);
    VSTEST_CHECK(!overSet.ok);

    // Position marking / reporting is owned by the program; JS has no markSorted method.
    auto noMarkSorted = RunJavaScriptSort(
        "function sort(a) { if (typeof a.markSorted !== 'undefined') throw new Error('markSorted exposed'); }",
        data, 0, 7);
    VSTEST_CHECK_MSG(noMarkSorted.ok, noMarkSorted.error);
    auto removedMarkSorted = RunJavaScriptSort("function sort(a) { a.markSorted(0); }", data, 0, 7);
    VSTEST_CHECK(!removedMarkSorted.ok);

    // Debug.Print does not add a newline; Debug.Println appends one. Both join
    // arguments with spaces and do not create sorting steps or change counters.
    auto debugPrint = RunJavaScriptSort(
        "function sort(a) { Debug.Print('a', a.length); Debug.Print('b'); Debug.Println('c'); "
        "Debug.Println(); Debug.Print('d'); }", data, 0, 7);
    VSTEST_CHECK_MSG(debugPrint.ok, debugPrint.error);
    if (debugPrint.ok) {
        VSTEST_CHECK(debugPrint.steps.empty());
        VSTEST_CHECK(debugPrint.debugOutput == "a 8bc\n\nd");
    }

    // Debug.Pause is disabled by default: no pause marker is recorded unless
    // the option is explicitly enabled.
    auto debugPauseDefault = RunJavaScriptSort(
        "function sort(a) { Debug.Pause(); a.swap(0, 1); }", data, 0, 7);
    VSTEST_CHECK_MSG(debugPauseDefault.ok, debugPauseDefault.error);
    if (debugPauseDefault.ok) {
        VSTEST_CHECK(debugPauseDefault.steps.size() == 1);
        if (!debugPauseDefault.steps.empty()) {
            VSTEST_CHECK(debugPauseDefault.steps[0].type == StepType::Swap);
        }
    }

    // Enabling Debug.Pause records an in-order pause marker without affecting counters.
    auto debugPause = RunJavaScriptSort(
        "function sort(a) { if (Debug.Pause() !== undefined) throw new Error('return'); a.swap(0, 1); "
        "Debug.Pause(); a.set(0, 9); }",
        data, 0, 7, kDefaultMaxSteps, kJsTimeoutMs, true);
    VSTEST_CHECK_MSG(debugPause.ok, debugPause.error);
    if (debugPause.ok) {
        VSTEST_CHECK(debugPause.steps.size() == 4);
        if (debugPause.steps.size() == 4) {
            VSTEST_CHECK(debugPause.steps[0].type == StepType::DebugPause);
            VSTEST_CHECK(debugPause.steps[1].type == StepType::Swap);
            VSTEST_CHECK(debugPause.steps[2].type == StepType::DebugPause);
            VSTEST_CHECK(debugPause.steps[2].i == kNoStepIndex && debugPause.steps[2].j == kNoStepIndex);
            VSTEST_CHECK(debugPause.steps[3].type == StepType::Assign);
        }
        std::vector<int> replay = data;
        SortStats stats;
        for (const Step& s : debugPause.steps) ApplyStep(s, replay, stats);
        VSTEST_CHECK(stats.swaps == 1 && stats.assignments == 3 && stats.compares == 0);
        VSTEST_CHECK((replay == std::vector<int>{9, 5, 2, 7, 4, 1, 8, 3}));
    }

    // Disabling Debug.Pause makes Debug.Pause() a no-op that records no marker.
    auto debugPauseOff = RunJavaScriptSort(
        "function sort(a) { Debug.Pause(); a.swap(0, 1); }", data, 0, 7,
        kDefaultMaxSteps, kJsTimeoutMs, false);
    VSTEST_CHECK_MSG(debugPauseOff.ok, debugPauseOff.error);
    if (debugPauseOff.ok) {
        VSTEST_CHECK(debugPauseOff.steps.size() == 1);
        if (!debugPauseOff.steps.empty()) {
            VSTEST_CHECK(debugPauseOff.steps[0].type == StepType::Swap);
        }
    }
}

void TestSortErrorsAndLimits() {
    VSTEST_SECTION("Syntax, runtime, validation, step-limit and timeout handling");
    const std::vector<int> data = {5, 9, 2, 7, 4, 1, 8, 3};

    auto syntax = RunJavaScriptSort("function sort(a) { let x = ; }", data, 0, 7);
    VSTEST_CHECK(!syntax.ok);
    VSTEST_CHECK(syntax.error.find("<custom>:1") != std::string::npos);

    auto missing = RunJavaScriptSort("function notSort(a) {}", data, 0, 7);
    VSTEST_CHECK(!missing.ok);
    VSTEST_CHECK(missing.error.find("sort") != std::string::npos);

    auto runtime = RunJavaScriptSort("function sort(a) { return notDefined(); }", data, 0, 7);
    VSTEST_CHECK(!runtime.ok);
    VSTEST_CHECK(runtime.error.find("notDefined") != std::string::npos);

    auto explicitThrow = RunJavaScriptSort("function sort(a) { throw new Error('boom'); }", data, 0, 7);
    VSTEST_CHECK(!explicitThrow.ok);
    VSTEST_CHECK(explicitThrow.error.find("boom") != std::string::npos);

    // CompareValue argument validation.
    auto cvBadIndex = RunJavaScriptSort("function sort(a) { a.CompareValue(a.length, 1); }", data, 0, 7);
    VSTEST_CHECK(!cvBadIndex.ok);
    VSTEST_CHECK(cvBadIndex.error.find("下标越界") != std::string::npos);

    auto cvNaN = RunJavaScriptSort("function sort(a) { a.CompareValue(0, 0 / 0); }", data, 0, 7);
    VSTEST_CHECK(!cvNaN.ok);
    VSTEST_CHECK(cvNaN.error.find("有限数字") != std::string::npos);

    auto cvInf = RunJavaScriptSort("function sort(a) { a.CompareValue(0, Infinity); }", data, 0, 7);
    VSTEST_CHECK(!cvInf.ok);
    VSTEST_CHECK(cvInf.error.find("有限数字") != std::string::npos);

    auto cvMissing = RunJavaScriptSort("function sort(a) { a.CompareValue(0); }", data, 0, 7);
    VSTEST_CHECK(!cvMissing.ok);

    auto limited = RunJavaScriptSort("function sort(a) { while (true) { a.swap(0, 1); } }", data, 0, 7,
                                     50, 5000);
    VSTEST_CHECK(!limited.ok);
    VSTEST_CHECK(limited.limitHit);
    VSTEST_CHECK(limited.error.find("上限") != std::string::npos);

    const auto t0 = std::chrono::steady_clock::now();
    auto timeout = RunJavaScriptSort("function sort(a) { while (true) {} }", data, 0, 7, 1000, 250);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - t0)
                               .count();
    VSTEST_CHECK(!timeout.ok);
    VSTEST_CHECK(timeout.timedOut);
    VSTEST_CHECK(timeout.error.find("超时") != std::string::npos);
    VSTEST_CHECK(elapsedMs < 1500);
}

}  // namespace

VSTEST_SUITE("scripting.js_sort", RunScriptingJsSortSuite) {
    TestSortPresets();
    TestApiCounters();
    TestJsLanguageFeatures();
    TestSortErrorsAndLimits();
}
