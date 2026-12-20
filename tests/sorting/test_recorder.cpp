// Sorting module tests: instrumented Recorder, step replay and counter semantics.
#include <cmath>
#include <cstdint>
#include <iostream>
#include <type_traits>
#include <vector>

#include "sorting/sort_engine.h"
#include "support/test_harness.h"

using namespace vs;

static_assert(std::is_same_v<decltype(Step::i), std::uint16_t>, "Step indices use uint16_t");
static_assert(std::is_same_v<decltype(Step::j), std::uint16_t>, "Step indices use uint16_t");
static_assert(std::is_same_v<decltype(Step::value), std::uint16_t>, "Step values use uint16_t");
static_assert(std::is_same_v<decltype(Step::value2), std::uint16_t>, "Step values use uint16_t");
static_assert(sizeof(Step) <= 24, "compact Step payload should not exceed 24 bytes");

namespace {

void TestRecorderOperations() {
    VSTEST_SECTION("Recorder operations, step payloads and counters");
    const std::vector<int> data = {5, 9, 2, 7, 4, 1, 8, 3};
    std::vector<int> buf = data;
    std::vector<Step> steps;

    {
        Recorder rec(buf, 0, 7, steps, 100);
        VSTEST_CHECK(rec.length() == 8);
        VSTEST_CHECK(rec.compare(0, 2) > 0);         // 5 vs 2
        VSTEST_CHECK(rec.compareValue(1, 9.0) == 0); // a[1] == 9.0
        VSTEST_CHECK(rec.compareValue(0, 5.5) < 0);  // 5 < 5.5
        VSTEST_CHECK(rec.get(1) == 9);
        rec.set(1, 2);
        rec.swap(0, 1);
        VSTEST_CHECK(rec.compareValues(3, 4) < 0);
    }

    VSTEST_CHECK(steps.size() == 7);
    VSTEST_CHECK(steps[0].type == StepType::Compare && steps[0].i == 0 && steps[0].j == 2);
    VSTEST_CHECK(steps[1].type == StepType::CompareValue && steps[1].i == 1 && steps[1].j == kNoStepIndex);
    VSTEST_CHECK(std::fabs(steps[1].number - 9.0) < 1e-12);
    VSTEST_CHECK(steps[2].type == StepType::CompareValue && std::fabs(steps[2].number - 5.5) < 1e-12);
    VSTEST_CHECK(steps[3].type == StepType::Access && steps[3].i == 1);
    VSTEST_CHECK(steps[4].type == StepType::Assign && steps[4].value == 2);
    VSTEST_CHECK(steps[5].type == StepType::Swap && steps[5].i == 0 && steps[5].j == 1);
    VSTEST_CHECK(steps[6].type == StepType::CompareValues && steps[6].value == 3 && steps[6].value2 == 4);

    std::vector<int> replay = data;
    SortStats stats;
    for (const Step& s : steps) ApplyStep(s, replay, stats);

    VSTEST_CHECK(stats.compares == 4);     // compare + 2x CompareValue + CompareValues
    VSTEST_CHECK(stats.accesses == 7);     // compare(2) + 2x CompareValue(2) + get(1) + swap(2)
    VSTEST_CHECK(stats.assignments == 3);  // set(1) + swap(2)
    VSTEST_CHECK(stats.swaps == 1);
    VSTEST_CHECK((replay == std::vector<int>{2, 5, 2, 7, 4, 1, 8, 3}));
    VSTEST_CHECK(replay == buf);
}

void TestDebugPauseStep() {
    VSTEST_SECTION("Recorder debugPause marker carries no counters or data changes");
    std::vector<int> buf = {3, 1, 2};
    std::vector<Step> steps;
    Recorder rec(buf, 0, 2, steps, 10);
    rec.debugPause();
    VSTEST_CHECK(steps.size() == 1);
    if (steps.size() == 1) {
        VSTEST_CHECK(steps[0].type == StepType::DebugPause);
        VSTEST_CHECK(steps[0].i == kNoStepIndex && steps[0].j == kNoStepIndex);
        std::vector<int> replay = buf;
        SortStats stats;
        ApplyStep(steps[0], replay, stats);
        VSTEST_CHECK(stats.compares == 0 && stats.accesses == 0 &&
                     stats.assignments == 0 && stats.swaps == 0);
        VSTEST_CHECK(replay == buf);
    }
}

void TestRangeLocalIndices() {
    VSTEST_SECTION("Recorder maps range-local indices to global step indices");
    std::vector<int> buf = {1, 9, 4, 6, 2, 8, 3, 7};
    std::vector<Step> steps;
    Recorder rec(buf, 2, 5, steps, 100);
    VSTEST_CHECK(rec.length() == 4);
    VSTEST_CHECK(rec.compareValue(0, 4.0) == 0);
    VSTEST_CHECK(rec.get(3) == 8);
    rec.set(3, 10);
    VSTEST_CHECK(steps.size() == 3);
    VSTEST_CHECK(steps[0].i == 2 && steps[0].type == StepType::CompareValue);
    VSTEST_CHECK(steps[1].i == 5 && steps[1].type == StepType::Access);
    VSTEST_CHECK(steps[2].i == 5 && steps[2].type == StepType::Assign && steps[2].value == 10);
    VSTEST_CHECK(buf[2] == 4 && buf[5] == 10);
}

void TestErrorsAndLimits() {
    VSTEST_SECTION("Bounds checking and step limits");
    std::vector<int> buf = {1, 2, 3, 4, 5, 6, 7, 8};
    std::vector<Step> steps;
    Recorder rec(buf, 0, 7, steps, 3);

    bool threw = false;
    try {
        rec.compareValue(8, 1.0);
    } catch (const SortError&) {
        threw = true;
    }
    VSTEST_CHECK(threw);

    threw = false;
    try {
        rec.compareValue(-1, 1.0);
    } catch (const SortError&) {
        threw = true;
    }
    VSTEST_CHECK(threw);

    rec.get(0);
    rec.get(1);
    rec.get(2);
    bool limitThrew = false;
    try {
        rec.get(3);
    } catch (const StepLimitError&) {
        limitThrew = true;
    }
    VSTEST_CHECK(limitThrew);
    VSTEST_CHECK(steps.size() == 3);
}

void TestCompactStepPayload() {
    VSTEST_SECTION("Compact uint16_t Step payload supports max size and value bounds");
    std::vector<int> buf(kMaxSize, 1);
    std::vector<Step> steps;
    Recorder rec(buf, 0, kMaxSize - 1, steps, 10);
    rec.set(kMaxSize - 1, kMaxStepValue);
    VSTEST_CHECK(rec.compareValues(kMaxStepValue, 0) > 0);
    VSTEST_CHECK(steps.size() == 2);
    VSTEST_CHECK(steps[0].type == StepType::Assign);
    VSTEST_CHECK(steps[0].i == kMaxSize - 1);
    VSTEST_CHECK(steps[0].j == kNoStepIndex);
    VSTEST_CHECK(steps[0].value == kMaxStepValue);
    VSTEST_CHECK(steps[1].type == StepType::CompareValues);
    VSTEST_CHECK(steps[1].i == kNoStepIndex && steps[1].j == kNoStepIndex);
    VSTEST_CHECK(steps[1].value == kMaxStepValue && steps[1].value2 == 0);

    std::vector<int> replay = std::vector<int>(kMaxSize, 1);
    SortStats stats;
    for (const Step& step : steps) ApplyStep(step, replay, stats);
    VSTEST_CHECK(replay[static_cast<std::size_t>(kMaxSize - 1)] == kMaxStepValue);

    auto expectSortError = [](auto&& fn) {
        bool threw = false;
        try {
            fn();
        } catch (const SortError&) {
            threw = true;
        }
        return threw;
    };
    VSTEST_CHECK(expectSortError([&] { rec.set(0, kMaxStepValue + 1); }));
    VSTEST_CHECK(expectSortError([&] { rec.set(0, -1); }));
    VSTEST_CHECK(expectSortError([&] { rec.compareValues(kMaxStepValue + 1, 0); }));
    VSTEST_CHECK(expectSortError([&] { rec.compareValues(0, -1); }));
}

void TestRangeSortedCheck() {
    VSTEST_SECTION("IsRangeSorted");
    const std::vector<int> data = {9, 1, 2, 3, 0, 8};
    VSTEST_CHECK(IsRangeSorted(data, 1, 3));
    VSTEST_CHECK(!IsRangeSorted(data, 0, 5));
    VSTEST_CHECK(IsRangeSorted(data, 4, 5));
    VSTEST_CHECK(IsRangeSorted(data, 2, 2));
    VSTEST_CHECK(!IsRangeSorted(data, 3, 2));
    VSTEST_CHECK(!IsRangeSorted(data, -1, 2));
}

void TestFindMisplacedIndices() {
    VSTEST_SECTION("FindMisplacedIndices checks both order and member integrity");
    const std::vector<int> sorted = {1, 2, 3, 4};
    const auto okMarks = FindMisplacedIndices(sorted, sorted, 0, 3);
    VSTEST_CHECK(okMarks.size() == sorted.size());
    bool anyWrong = false;
    for (unsigned char mark : okMarks) anyWrong = anyWrong || mark != 0;
    VSTEST_CHECK(!anyWrong);

    const std::vector<int> unsorted = {1, 3, 2, 4};
    const auto marks = FindMisplacedIndices(unsorted, sorted, 0, 3);
    VSTEST_CHECK(marks.size() == 4);
    VSTEST_CHECK(marks[0] == 0 && marks[1] == 1 && marks[2] == 1 && marks[3] == 0);

    // A sorted result with modified or lost members must still fail verification.
    const std::vector<int> wrongMembers = {1, 2, 2, 4};
    const auto memberMarks = FindMisplacedIndices(wrongMembers, sorted, 0, 3);
    VSTEST_CHECK(memberMarks[0] == 0 && memberMarks[1] == 0 && memberMarks[2] == 1 &&
                 memberMarks[3] == 0);
    const std::vector<int> allZero = {0, 0, 0, 0};
    const auto zeroMarks = FindMisplacedIndices(allZero, sorted, 0, 3);
    for (unsigned char mark : zeroMarks) VSTEST_CHECK(mark == 1);

    // Only positions inside [L, R] are checked, and outside entries stay clear.
    const std::vector<int> partialRef = {9, 3, 1, 2, 0, 8};
    const std::vector<int> partial = {9, 3, 1, 2, 0, 8};
    const auto partialMarks = FindMisplacedIndices(partial, partialRef, 1, 3);
    VSTEST_CHECK(partialMarks[0] == 0 && partialMarks[4] == 0 && partialMarks[5] == 0);
    VSTEST_CHECK(partialMarks[1] == 1 && partialMarks[2] == 1 && partialMarks[3] == 1);

    // Duplicates are compared against the sorted original range at each position.
    const std::vector<int> duplicates = {2, 1, 1};
    const auto dupMarks = FindMisplacedIndices(duplicates, duplicates, 0, 2);
    VSTEST_CHECK(dupMarks[0] == 1 && dupMarks[1] == 0 && dupMarks[2] == 1);

    const auto invalid = FindMisplacedIndices(unsorted, sorted, 2, 1);
    VSTEST_CHECK(invalid.size() == unsorted.size());
    for (unsigned char mark : invalid) VSTEST_CHECK(mark == 0);
}

}  // namespace

VSTEST_SUITE("sorting.recorder", RunSortingRecorderSuite) {
    TestRecorderOperations();
    TestDebugPauseStep();
    TestRangeLocalIndices();
    TestErrorsAndLimits();
    TestCompactStepPayload();
    TestRangeSortedCheck();
    TestFindMisplacedIndices();
}
