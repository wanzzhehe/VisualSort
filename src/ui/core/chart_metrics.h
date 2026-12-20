#pragma once

#include <algorithm>
#include <cmath>

namespace vs::ui {

// Shared bar geometry for the chart renderer and hover/hit-testing.
//
// Bar widths are a single integer device-pixel constant `barPx`, while the
// remaining width is distributed across the (count - 1) gaps as evenly as
// possible using integer Bresenham spacing: gap widths differ by at most one
// pixel and the whole pattern spans [startPx, endPx) with minimal side padding.
// For 200 bars at 150% DPI this yields 4px bars and 2-3px gaps filling the full
// plot width instead of leaving large empty margins on both sides.
struct ChartBarLayout {
    float plotLeft = 0.0f;
    float plotRight = 0.0f;
    float scale = 1.0f;
    int count = 0;
    int stepPx = 1;        // nominal barPx + base gapPx
    int barPx = 1;         // constant integer bar width in device pixels
    int gapPx = 0;         // base gap between adjacent bars (extra pixels distributed evenly)
    int startPx = 0;       // left edge of the first bar in device pixels
    int endPx = 1;         // exclusive right edge of the last bar in device pixels
    int gapTotalPx = 0;    // total gap pixels distributed among (count - 1) gaps
    bool dense = false;    // true when fewer pixels than bars (1px overlapping columns)

    int GapBefore(int index) const {
        if (gapTotalPx <= 0 || count <= 1 || index <= 0) return 0;
        if (index >= count) index = count - 1;
        return static_cast<int>((static_cast<long long>(index) * gapTotalPx) / (count - 1));
    }
    float LeftPx(int index) const {
        if (dense) {
            const int span = std::max(1, endPx - startPx);
            return static_cast<float>(startPx + (index * span) / count);
        }
        return static_cast<float>(startPx + index * barPx + GapBefore(index));
    }
    float RightPx(int index) const {
        if (dense) {
            return std::min(static_cast<float>(endPx), LeftPx(index) + 1.0f);
        }
        return std::min(static_cast<float>(endPx), LeftPx(index) + static_cast<float>(barPx));
    }
    float CenterXPx(int index) const { return (LeftPx(index) + RightPx(index)) * 0.5f; }
    float CenterLogical(int index) const { return CenterXPx(index) / scale; }
    float LeftLogical(int index) const { return LeftPx(index) / scale; }
    float RightLogical(int index) const { return RightPx(index) / scale; }
    float StepLogical() const {
        return static_cast<float>(std::max(1, endPx - startPx)) /
               static_cast<float>(std::max(1, count)) / scale;
    }
    float BarWidthLogical() const { return static_cast<float>(barPx) / scale; }

    // Maps a logical x coordinate to the bar column under the pointer.
    int IndexAtLogicalX(float logicalX) const {
        if (count <= 0) return -1;
        const float px = logicalX * scale;
        if (px < static_cast<float>(startPx) || px >= static_cast<float>(endPx)) return -1;
        if (dense) {
            const float span = static_cast<float>(std::max(1, endPx - startPx));
            const int index = static_cast<int>(std::floor((px - static_cast<float>(startPx)) *
                                                          static_cast<float>(count) / span));
            return index >= 0 && index < count ? index : -1;
        }
        // Last bar whose left edge is <= px (gaps belong to the preceding bar).
        int lo = 0;
        int hi = count - 1;
        while (lo < hi) {
            const int mid = lo + (hi - lo + 1) / 2;
            if (LeftPx(mid) <= px) {
                lo = mid;
            } else {
                hi = mid - 1;
            }
        }
        return lo;
    }
};

inline ChartBarLayout ComputeChartBarLayout(float plotLeft, float plotRight, int count, float dpiScale) {
    ChartBarLayout layout;
    layout.plotLeft = plotLeft;
    layout.plotRight = plotRight;
    layout.scale = std::max(0.5f, dpiScale);
    layout.count = std::max(1, count);

    const float clampedLeft = plotLeft * layout.scale;
    const float clampedRight = plotRight * layout.scale;
    const int startPx = static_cast<int>(std::lround(clampedLeft));
    const int endPx = std::max(startPx + 1, static_cast<int>(std::floor(clampedRight + 0.001f)));
    const int spanPx = std::max(1, endPx - startPx);
    layout.startPx = startPx;
    layout.endPx = endPx;

    const float slotLogical = (static_cast<float>(spanPx) / layout.scale) /
                              static_cast<float>(layout.count);
    const float gapLogical = std::clamp(slotLogical * 0.28f, 1.0f, 4.0f);
    const float barLogical = std::clamp(slotLogical - gapLogical, 1.6f, 64.0f);

    if (spanPx < layout.count) {
        // Fewer pixels than bars: 1px overlapping columns covering the plot width.
        layout.dense = true;
        layout.barPx = 1;
        layout.gapPx = 0;
        layout.stepPx = 1;
        layout.gapTotalPx = 0;
        return layout;
    }

    const int baseStepPx = std::max(1, spanPx / layout.count);
    const int desiredGapPx = baseStepPx >= 2
                                 ? std::clamp(static_cast<int>(std::lround(gapLogical * layout.scale)), 1,
                                              baseStepPx - 1)
                                 : 0;
    const int barTargetPx = std::max(1, static_cast<int>(std::lround(barLogical * layout.scale)));
    int barPx = std::clamp(barTargetPx, 1, std::max(1, baseStepPx - desiredGapPx));
    if (layout.count == 1) barPx = spanPx;

    int barTotalPx = barPx * layout.count;
    if (barTotalPx > spanPx) {
        barPx = std::max(1, spanPx / layout.count);
        barTotalPx = barPx * layout.count;
    }
    const int gapTotalPx = std::max(0, spanPx - barTotalPx);
    layout.barPx = barPx;
    layout.gapTotalPx = gapTotalPx;
    layout.gapPx = layout.count > 1 ? gapTotalPx / (layout.count - 1) : 0;
    layout.stepPx = layout.barPx + layout.gapPx;
    layout.dense = false;
    return layout;
}

}  // namespace vs::ui
