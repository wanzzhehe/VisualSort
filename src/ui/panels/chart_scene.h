#pragma once

#include <string>
#include <vector>

#include "ui/core/chart_primitives.h"
#include "ui/core/gdi_utils.h"
#include "ui/core/ui_model.h"

namespace vs::ui {

// Text / label metadata produced alongside the plot primitives. All rects and
// positions here are logical window coordinates drawn with GDI+ on top of the
// chart layer.
struct ChartAxisLabel {
    Gdiplus::RectF rect;
    std::wstring text;
};

struct ChartIndexTick {
    int index = 0;
    Gdiplus::RectF rect;
    Gdiplus::Color color;
};

struct ChartValueLabel {
    Gdiplus::RectF rect;
    Gdiplus::Color color;
    std::wstring text;
};

// One frame's complete chart plot description: primitives for the GPU / GDI+
// fallback backend plus the labels that are drawn as text afterwards.
struct ChartScene {
    std::vector<ChartPrimitive> primitives;  // card-local physical pixels
    std::vector<ChartAxisLabel> axisLabels;
    std::vector<ChartIndexTick> indexTicks;
    std::vector<ChartValueLabel> valueLabels;
    int originX = 0;      // card top-left in window physical pixels
    int originY = 0;
    int pixelWidth = 0;
    int pixelHeight = 0;
};

// Builds the plot layer (range backdrop, grid, bars, baseline, markers, tick
// marks) and the label metadata from the current chart model. Pure computation:
// no Graphics / device access, so it is shared by the rendering backends and
// covered by unit tests.
ChartScene BuildChartScene(const ChartModel& model, const Gdiplus::RectF& card, float dpiScale);

}  // namespace vs::ui
