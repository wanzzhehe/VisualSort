#pragma once

#include <algorithm>
#include <cmath>

#include "ui/core/gdi_utils.h"

namespace vs::ui {

// Shared bar geometry for the chart renderer and hover/hit-testing.
//
// To keep both stripe widths and inter-bar gaps perfectly uniform at any DPI
// scale, the layout is defined by two integer device-pixel constants:
//   stepPx = barPx + gapPx   (constant centre-to-centre pitch)
//   gapPx  = constant empty pixels between adjacent bars
// The resulting n*barPx + (n-1)*gapPx pattern is centred inside the plot area.
// (For 200 bars on a 150% DPI display this yields e.g. 4px bars and 2px gaps
// instead of alternating 1px/2px gaps.)
struct ChartBarLayout {
    float plotLeft = 0.0f;
    float plotRight = 0.0f;
    float scale = 1.0f;
    int count = 0;
    int stepPx = 1;   // barPx + gapPx
    int barPx = 1;    // constant integer bar width in device pixels
    int gapPx = 0;    // constant integer gap between adjacent bars in device pixels
    int startPx = 0;  // left edge of the first bar in device pixels
    bool dense = false;  // true when fewer pixels than bars (sub-pixel pitch fallback)
    float denseLeftPx = 0.0f;
    float denseWidthPx = 1.0f;

    float LeftPx(int index) const {
        if (dense) {
            return denseLeftPx + std::floor(static_cast<float>(index) * denseWidthPx /
                                            static_cast<float>(count));
        }
        return static_cast<float>(startPx + index * stepPx);
    }
    float RightPx(int index) const {
        if (dense) {
            // Dense mode prioritises covering every bar slot over gaps: adjacent
            // bars share their boundary (widths 1-2px when the plot is wide
            // enough, or 1px overlapping columns when it is not).
            const float nextLeft = denseLeftPx + std::floor(static_cast<float>(index + 1) * denseWidthPx /
                                                            static_cast<float>(count));
            return std::min(denseLeftPx + denseWidthPx, std::max(LeftPx(index) + 1.0f, nextLeft));
        }
        return LeftPx(index) + static_cast<float>(barPx);
    }
    float CenterXPx(int index) const {
        if (dense) return (LeftPx(index) + RightPx(index)) * 0.5f;
        return LeftPx(index) + static_cast<float>(barPx) * 0.5f;
    }
    float CenterLogical(int index) const { return CenterXPx(index) / scale; }
    float LeftLogical(int index) const { return LeftPx(index) / scale; }
    float RightLogical(int index) const { return RightPx(index) / scale; }
    float StepLogical() const {
        if (dense) return denseWidthPx / static_cast<float>(count) / scale;
        return static_cast<float>(stepPx) / scale;
    }
    float BarWidthLogical() const { return static_cast<float>(barPx) / scale; }

    // Maps a logical x coordinate to the nearest bar slot (half the constant
    // gap is considered part of each bar's hit area).
    int IndexAtLogicalX(float logicalX) const {
        if (count <= 0) return -1;
        if (dense) {
            const float px = logicalX * scale - denseLeftPx;
            if (px < 0.0f || px >= denseWidthPx) return -1;
            const int index = static_cast<int>(std::floor(px * static_cast<float>(count) / denseWidthPx));
            return index >= 0 && index < count ? index : -1;
        }
        const float px = logicalX * scale - static_cast<float>(startPx) + static_cast<float>(gapPx) * 0.5f;
        if (px < 0.0f) return -1;
        const int index = static_cast<int>(std::floor(px / static_cast<float>(stepPx)));
        if (index < 0 || index >= count) return -1;
        return index;
    }
};

inline ChartBarLayout ComputeChartBarLayout(float plotLeft, float plotRight, int count, float dpiScale) {
    ChartBarLayout layout;
    layout.plotLeft = plotLeft;
    layout.plotRight = plotRight;
    layout.scale = std::max(0.5f, dpiScale);
    layout.count = std::max(1, count);

    const float plotWidth = std::max(1.0f, plotRight - plotLeft);
    const float plotWidthPx = plotWidth * layout.scale;
    const float slotLogical = plotWidth / static_cast<float>(layout.count);
    const float gapLogical = std::clamp(slotLogical * 0.28f, 1.0f, 4.0f);
    const float barLogical = std::clamp(slotLogical - gapLogical, 1.6f, 64.0f);

    // Constant integer pitch: floor(plotWidthPx / count) always fits. When the
    // pitch degenerates to one device pixel (high-density charts such as
    // N = 1000 at 150% DPI, or a plot narrower than the bar count at 100% DPI),
    // an integer pattern would leave very wide side padding, so fall back to a
    // dense 1px-column spread that spans the whole plot width evenly.
    const int stepPx = std::max(1, static_cast<int>(std::floor(plotWidthPx / static_cast<float>(layout.count))));
    const int desiredGapPx = stepPx >= 2
                                 ? std::clamp(static_cast<int>(std::lround(gapLogical * layout.scale)), 1, stepPx - 1)
                                 : 0;
    const int barTargetPx = std::max(1, static_cast<int>(std::lround(barLogical * layout.scale)));
    const int barPx = std::clamp(barTargetPx, 1, std::max(1, stepPx - desiredGapPx));

    layout.stepPx = stepPx;
    layout.barPx = barPx;
    layout.gapPx = stepPx - barPx;
    if (stepPx <= 1) {
        layout.dense = true;
        layout.denseLeftPx = plotLeft * layout.scale;
        layout.denseWidthPx = plotWidthPx;
        layout.barPx = 1;
        layout.gapPx = 0;
        layout.stepPx = 1;
        layout.startPx = static_cast<int>(std::floor(layout.denseLeftPx));
    } else {
        const int patternPx = (layout.count - 1) * layout.stepPx + layout.barPx;
        layout.startPx = static_cast<int>(
            std::lround(plotLeft * layout.scale + (plotWidthPx - static_cast<float>(patternPx)) * 0.5f));
    }
    return layout;
}

// Plot geometry of the chart card (header lanes, plot bounds and bar scale).
// Shared by the chart renderer and the app's pointer / tooltip mapping.
struct ChartGeometry {
    float plotLeft = 0.0f;
    float plotRight = 0.0f;
    float slotWidth = 10.0f;
    float laneTop = 0.0f;
    float barTopLimit = 0.0f;
    float barsBottom = 0.0f;
    float maxBarHeight = 100.0f;
    bool showValues = false;
};

inline ChartGeometry ComputeChartGeometry(const Gdiplus::RectF& card, int count) {
    ChartGeometry c;
    const int n = std::max(1, count);
    c.plotLeft = card.X + 58.0f;
    c.plotRight = card.GetRight() - 20.0f;
    c.slotWidth = (c.plotRight - c.plotLeft) / static_cast<float>(n);
    c.showValues = n <= 30;
    c.laneTop = card.Y + 100.0f;
    c.barTopLimit = c.laneTop + 28.0f + (c.showValues ? 18.0f : 0.0f);
    c.barsBottom = card.GetBottom() - 38.0f;
    if (c.barsBottom - c.barTopLimit < 70.0f) c.barTopLimit = c.barsBottom - 70.0f;
    c.maxBarHeight = std::max(20.0f, c.barsBottom - c.barTopLimit);
    return c;
}

}  // namespace vs::ui
