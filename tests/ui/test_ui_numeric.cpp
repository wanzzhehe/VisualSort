// UI module tests: numeric input ranges, clamping and slider mappings.
#include <algorithm>
#include <cmath>
#include <iostream>

#include "config.h"
#include "support/test_harness.h"
#include "ui/core/chart_metrics.h"
#include "ui/core/numeric_ranges.h"

using namespace vs;
using namespace vs::ui::numeric;
using vs::ui::ChartBarLayout;
using vs::ui::ComputeChartBarLayout;

namespace {

void TestValueRangeFields() {
    VSTEST_SECTION("Value range fields clamp and keep min <= max");
    VSTEST_CHECK(ClampValueBound(0) == kMinValue);
    VSTEST_CHECK(ClampValueBound(1) == kMinValue);
    VSTEST_CHECK(ClampValueBound(999) == kMaxValue);
    VSTEST_CHECK(ClampValueBound(1000) == kMaxValue);

    int minValue = 1;
    int maxValue = 999;
    ApplyValueField(true, 100, minValue, maxValue);
    VSTEST_CHECK(minValue == 100 && maxValue == 999);

    // Raising min while max is already larger leaves max unchanged.
    ApplyValueField(true, 800, minValue, maxValue);
    VSTEST_CHECK(minValue == 800 && maxValue == 999);

    // Raising min above max moves max up to keep the range valid.
    minValue = 100;
    maxValue = 200;
    ApplyValueField(true, 300, minValue, maxValue);
    VSTEST_CHECK(minValue == 300 && maxValue == 300);

    // Lowering max below min moves min down to keep the range valid.
    minValue = 500;
    maxValue = 800;
    ApplyValueField(false, 300, minValue, maxValue);
    VSTEST_CHECK(minValue == 300 && maxValue == 300);

    // Inputs are clamped into [1, 999] before range adjustment.
    ApplyValueField(true, -5, minValue, maxValue);
    VSTEST_CHECK(minValue == kMinValue && maxValue == 300);
    ApplyValueField(false, 2000, minValue, maxValue);
    VSTEST_CHECK(minValue == kMinValue && maxValue == kMaxValue);

    // Equal bounds are allowed.
    int flatMin = 42;
    int flatMax = 42;
    ApplyValueField(false, 42, flatMin, flatMax);
    VSTEST_CHECK(flatMin == 42 && flatMax == 42);
}

void TestIndexRangeFields() {
    VSTEST_SECTION("L/R range fields clamp to N and keep L <= R");
    VSTEST_CHECK(ClampIndexBound(-3, 48) == 0);
    VSTEST_CHECK(ClampIndexBound(0, 48) == 0);
    VSTEST_CHECK(ClampIndexBound(47, 48) == 47);
    VSTEST_CHECK(ClampIndexBound(48, 48) == 47);
    VSTEST_CHECK(ClampIndexBound(999, 48) == 47);

    int rangeL = 0;
    int rangeR = 47;
    ApplyIndexField(true, 48, 60, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 47 && rangeR == 47);

    ApplyIndexField(false, 48, 0, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 0 && rangeR == 0);

    // Raising L past R extends R; lowering R below L pulls L down.
    rangeL = 10;
    rangeR = 20;
    ApplyIndexField(true, 48, 30, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 30 && rangeR == 30);
    rangeL = 10;
    rangeR = 20;
    ApplyIndexField(false, 48, 5, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 5 && rangeR == 5);

    // Clamped inputs still keep the range valid at both ends.
    rangeL = 10;
    rangeR = 20;
    ApplyIndexField(true, 48, -10, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 0 && rangeR == 20);
    ApplyIndexField(false, 48, 999, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 0 && rangeR == 47);
}

void TestSizeAndRangeResize() {
    VSTEST_SECTION("Data size clamps to configured range and resizes the sort range");
    VSTEST_CHECK(kMaxSize == VISUALSORT_CONFIG_MAX_DATA_SIZE);
    VSTEST_CHECK(ClampSize(-100) == kMinSize);
    VSTEST_CHECK(ClampSize(kMinSize - 1) == kMinSize);
    VSTEST_CHECK(ClampSize(kMinSize) == kMinSize);
    const int midSize = std::min(120, kMaxSize);
    VSTEST_CHECK(ClampSize(midSize) == midSize);
    const int belowMax = std::max(kMinSize, kMaxSize - 1);
    VSTEST_CHECK(ClampSize(belowMax) == belowMax);
    VSTEST_CHECK(ClampSize(kMaxSize) == kMaxSize);
    VSTEST_CHECK(ClampSize(kMaxSize + 1) == kMaxSize);
    VSTEST_CHECK(ClampSize(kMaxSize + 5000) == kMaxSize);

    int rangeL = 0;
    int rangeR = std::min(48, kMaxSize) - 1;
    const int baseSize = static_cast<int>(rangeR) + 1;
    ResizeRange(baseSize, kMinSize, rangeL, rangeR);
    VSTEST_CHECK(rangeL == 0 && rangeR == kMinSize - 1);

    if (kMaxSize >= 120) {
        rangeL = 0;
        rangeR = 47;
        ResizeRange(48, 120, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 0 && rangeR == 119);
        ResizeRange(120, 8, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 0 && rangeR == 7);

        // Partial ranges stay unchanged when they still fit.
        rangeL = 5;
        rangeR = 20;
        ResizeRange(48, 120, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 5 && rangeR == 20);

        // Partial ranges are clamped to the new upper bound.
        rangeL = 10;
        rangeR = 20;
        ResizeRange(48, 16, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 10 && rangeR == 15);

        // Degenerate clamp when the whole partial range is beyond the new end.
        rangeL = 30;
        rangeR = 40;
        ResizeRange(48, 20, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 19 && rangeR == 19);

        // Out-of-bounds size input is clamped before resizing the range.
        rangeL = 0;
        rangeR = 47;
        ResizeRange(48, 5000, rangeL, rangeR);
        VSTEST_CHECK(rangeL == 0 && rangeR == kMaxSize - 1);
    }

    VSTEST_CHECK(SizeFromNormalized(-1.0f) == kMinSize);
    VSTEST_CHECK(SizeFromNormalized(0.0f) == kMinSize);
    VSTEST_CHECK(SizeFromNormalized(0.5f) ==
                 static_cast<int>(std::lround((kMinSize + kMaxSize) / 2.0)));
    VSTEST_CHECK(SizeFromNormalized(1.0f) == kMaxSize);
    VSTEST_CHECK(SizeFromNormalized(2.0f) == kMaxSize);
}

void TestChartLayoutForMaxSize() {
    VSTEST_SECTION("Chart bar layout supports 1000 bars");
    // 150% DPI, default plot width: a 1-device-pixel pitch would leave wide
    // side padding, so the dense spread spans the full plot width instead.
    const ChartBarLayout hd = ComputeChartBarLayout(76.0f, 977.0f, 1000, 1.5f);
    const float hdLeft = 76.0f * 1.5f;
    const float hdRight = 977.0f * 1.5f;
    VSTEST_CHECK(hd.dense == true);
    VSTEST_CHECK(hd.stepPx == 1 && hd.barPx == 1 && hd.gapPx == 0);
    VSTEST_CHECK(hd.LeftPx(0) >= hdLeft - 0.01f);
    VSTEST_CHECK(hd.RightPx(999) <= hdRight + 0.01f);
    // Both sides only keep sub-slot margins: no wide left/right padding.
    VSTEST_CHECK(hd.LeftPx(0) - hdLeft < 1.01f);
    VSTEST_CHECK(hdRight - hd.RightPx(999) < 2.01f);
    bool spread = true;
    bool gapless = true;
    for (int i = 0; i < 1000; ++i) {
        const float width = hd.RightPx(i) - hd.LeftPx(i);
        spread = spread && width >= 1.0f && width <= 2.0f;
        if (i + 1 < 1000) gapless = gapless && hd.RightPx(i) == hd.LeftPx(i + 1);
    }
    VSTEST_CHECK(spread);
    VSTEST_CHECK(gapless);
    VSTEST_CHECK(hd.IndexAtLogicalX(hd.CenterLogical(0)) == 0);
    VSTEST_CHECK(hd.IndexAtLogicalX(hd.CenterLogical(500)) >= 0);
    VSTEST_CHECK(hd.IndexAtLogicalX(hd.CenterLogical(500)) < 1000);
    VSTEST_CHECK(hd.IndexAtLogicalX(hd.CenterLogical(999)) == 999);

    // Lower densities keep the strict integer bar-width / gap pattern.
    const ChartBarLayout normal = ComputeChartBarLayout(76.0f, 977.0f, 200, 1.5f);
    VSTEST_CHECK(normal.dense == false);
    VSTEST_CHECK(normal.stepPx >= 2 && normal.barPx >= 1 && normal.gapPx >= 1);
    VSTEST_CHECK(normal.stepPx == normal.barPx + normal.gapPx);

    // 100% DPI: plot is narrower than 1000px, so the dense fallback maps every
    // bar inside the plot area without overflowing.
    const ChartBarLayout sd = ComputeChartBarLayout(76.0f, 977.0f, 1000, 1.0f);
    VSTEST_CHECK(sd.dense == true);
    VSTEST_CHECK(sd.barPx == 1 && sd.gapPx == 0 && sd.stepPx == 1);
    VSTEST_CHECK(sd.LeftPx(0) >= 76.0f - 0.01f);
    VSTEST_CHECK(sd.RightPx(999) <= 977.0f + 0.01f);
    VSTEST_CHECK(sd.RightPx(999) >= 977.0f - 2.01f);
    VSTEST_CHECK(sd.IndexAtLogicalX(sd.CenterLogical(0)) == 0);
    VSTEST_CHECK(sd.IndexAtLogicalX(sd.CenterLogical(500)) >= 0);
    VSTEST_CHECK(sd.IndexAtLogicalX(sd.CenterLogical(500)) < 1000);
}

void TestScriptLimitsRange() {
    VSTEST_SECTION("Script max steps and timeout clamp to configured ranges");
    VSTEST_CHECK(ClampScriptMaxSteps(-5) == kMinScriptMaxSteps);
    VSTEST_CHECK(ClampScriptMaxSteps(0) == kMinScriptMaxSteps);
    VSTEST_CHECK(ClampScriptMaxSteps(kMinScriptMaxSteps) == kMinScriptMaxSteps);
    VSTEST_CHECK(ClampScriptMaxSteps(1200000) == 1200000);
    VSTEST_CHECK(ClampScriptMaxSteps(kMaxScriptMaxSteps) == kMaxScriptMaxSteps);
    VSTEST_CHECK(ClampScriptMaxSteps(kMaxScriptMaxSteps + 1) == kMaxScriptMaxSteps);

    VSTEST_CHECK(ClampScriptTimeoutMs(-10) == kMinScriptTimeoutMs);
    VSTEST_CHECK(ClampScriptTimeoutMs(0) == kMinScriptTimeoutMs);
    VSTEST_CHECK(ClampScriptTimeoutMs(kMinScriptTimeoutMs) == kMinScriptTimeoutMs);
    VSTEST_CHECK(ClampScriptTimeoutMs(3000) == 3000);
    VSTEST_CHECK(ClampScriptTimeoutMs(kMaxScriptTimeoutMs) == kMaxScriptTimeoutMs);
    VSTEST_CHECK(ClampScriptTimeoutMs(kMaxScriptTimeoutMs + 1) == kMaxScriptTimeoutMs);
}

void TestSpeedRange() {
    VSTEST_SECTION("Playback speed clamps to configured range and maps from slider");
    VSTEST_CHECK(kMaxSpeed == VISUALSORT_CONFIG_MAX_ANIMATION_SPEED);
    VSTEST_CHECK(kMaxSpeed >= kMinSpeed);
    VSTEST_CHECK(ClampSpeed(-10) == kMinSpeed);
    VSTEST_CHECK(ClampSpeed(0) == kMinSpeed);
    VSTEST_CHECK(ClampSpeed(2) == kMinSpeed);
    if (kMaxSpeed >= 90) VSTEST_CHECK(ClampSpeed(90) == 90);
    VSTEST_CHECK(ClampSpeed(kMaxSpeed) == kMaxSpeed);
    VSTEST_CHECK(ClampSpeed(kMaxSpeed + 1) == kMaxSpeed);
    VSTEST_CHECK(ClampSpeed(kMaxSpeed + 1000) == kMaxSpeed);

    VSTEST_CHECK(std::fabs(SpeedFromNormalized(-1.0f) - 2.0) < 1e-9);
    VSTEST_CHECK(std::fabs(SpeedFromNormalized(0.0f) - 2.0) < 1e-9);
    VSTEST_CHECK(std::fabs(SpeedFromNormalized(1.0f) - static_cast<double>(kMaxSpeed)) < 1e-9);
    VSTEST_CHECK(std::fabs(SpeedFromNormalized(2.0f) - static_cast<double>(kMaxSpeed)) < 1e-9);
    const double mid = SpeedFromNormalized(0.5f);
    VSTEST_CHECK(mid >= 2.0 && mid <= static_cast<double>(kMaxSpeed));
    VSTEST_CHECK(SpeedFromSliderPosition(0.0f) == kMinSpeed);
    VSTEST_CHECK(SpeedFromSliderPosition(1.0f) == kMaxSpeed);
    VSTEST_CHECK(SpeedFromSliderPosition(-1.0f) == kMinSpeed);
    VSTEST_CHECK(SpeedFromSliderPosition(2.0f) == kMaxSpeed);

    int previous = kMinSpeed;
    bool monotonic = true;
    for (int i = 1; i <= 100; ++i) {
        const int speed = SpeedFromSliderPosition(static_cast<float>(i) / 100.0f);
        monotonic = monotonic && speed >= previous;
        monotonic = monotonic && speed >= kMinSpeed && speed <= kMaxSpeed;
        previous = speed;
    }
    VSTEST_CHECK(monotonic);
}

}  // namespace

VSTEST_SUITE("ui.numeric_ranges", RunUiNumericRangesSuite) {
    TestValueRangeFields();
    TestIndexRangeFields();
    TestSizeAndRangeResize();
    TestChartLayoutForMaxSize();
    TestScriptLimitsRange();
    TestSpeedRange();
}
