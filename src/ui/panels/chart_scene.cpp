#include "ui/panels/chart_scene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "ui/core/chart_metrics.h"
#include "ui/core/theme.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {

void ToRgba(const Color& color, float out[4]) {
    out[0] = static_cast<float>(color.GetR()) / 255.0f;
    out[1] = static_cast<float>(color.GetG()) / 255.0f;
    out[2] = static_cast<float>(color.GetB()) / 255.0f;
    out[3] = static_cast<float>(color.GetA()) / 255.0f;
}

ChartPrimitive MakeRect(float x, float y, float width, float height, const Color& color) {
    ChartPrimitive primitive;
    primitive.shape = ChartPrimitive::Shape::RoundedRect;
    primitive.x = x;
    primitive.y = y;
    primitive.width = width;
    primitive.height = height;
    ToRgba(color, primitive.color);
    return primitive;
}

ChartPrimitive MakeRoundedRect(float x, float y, float width, float height, float radiusTop,
                               float radiusBottom, const Color& color) {
    ChartPrimitive primitive = MakeRect(x, y, width, height, color);
    primitive.radiusTop = radiusTop;
    primitive.radiusBottom = radiusBottom;
    return primitive;
}

ChartPrimitive MakeTriangleDown(float x, float y, float width, float height, const Color& color) {
    ChartPrimitive primitive = MakeRect(x, y, width, height, color);
    primitive.shape = ChartPrimitive::Shape::TriangleDown;
    return primitive;
}

bool HighlightForIndex(const ChartModel& model, int index, Color& top, Color& bottom) {
    if (!model.hasActiveStep) return false;
    const Step& s = model.activeStep;
    Color base;
    switch (s.type) {
        case StepType::Compare:
            if (index == s.i) {
                base = Rgb(0xFFD166);
            } else if (index == s.j) {
                base = Rgb(0xFF9F5A);
            } else {
                return false;
            }
            break;
        case StepType::CompareValue:
            if (index != s.i) return false;
            base = Rgb(0xFFD166);
            break;
        case StepType::Access:
            if (index != s.i) return false;
            base = Rgb(0x5FDBFF);
            break;
        case StepType::Assign:
            if (index != s.i) return false;
            base = Rgb(0xD6A2FF);
            break;
        case StepType::Swap:
            if (index != s.i && index != s.j) return false;
            base = Rgb(0x5DE795);
            break;
        default:
            return false;
    }
    top = base;
    bottom = Darken(base, 0.24f);
    return true;
}

}  // namespace

ChartScene BuildChartScene(const ChartModel& model, const RectF& card, float dpiScale) {
    ChartScene scene;
    const int n = model.data ? static_cast<int>(model.data->size()) : 0;
    if (n <= 0) return scene;

    const float scale = std::max(0.5f, dpiScale);
    const int originX = static_cast<int>(std::lround(card.X * scale));
    const int originY = static_cast<int>(std::lround(card.Y * scale));
    scene.originX = originX;
    scene.originY = originY;
    scene.pixelWidth = std::max(1, static_cast<int>(std::lround(card.Width * scale)));
    scene.pixelHeight = std::max(1, static_cast<int>(std::lround(card.Height * scale)));

    const ChartGeometry geom = ComputeChartGeometry(card, n);
    const ChartBarLayout bars = ComputeChartBarLayout(geom.plotLeft, geom.plotRight, n, scale);
    const float maxValue = std::max(1.0f, model.maxValue);
    const float barsBottom = geom.barsBottom;
    const float plotLeftPx = geom.plotLeft * scale;

    const int rangeL = std::clamp(model.rangeL, 0, n - 1);
    const int rangeR = std::clamp(model.rangeR, rangeL, n - 1);
    const float rangeX0 = bars.LeftLogical(rangeL);
    const float rangeX1 = bars.RightLogical(rangeR);
    const RectF rangeRect(rangeX0, geom.laneTop, std::max(2.0f, rangeX1 - rangeX0),
                          barsBottom + 4.0f - geom.laneTop);

    auto localX = [&](float logicalX) { return logicalX * scale - static_cast<float>(originX); };
    auto localY = [&](float logicalY) { return logicalY * scale - static_cast<float>(originY); };

    // Range backdrop and its top accent capsule.
    if (rangeL != 0 || rangeR != n - 1) {
        scene.primitives.push_back(MakeRect(localX(rangeRect.X), localY(rangeRect.Y), rangeRect.Width * scale,
                                            rangeRect.Height * scale, Rgb(0x14203A)));
    }
    if (rangeRect.Width > 18.0f) {
        scene.primitives.push_back(MakeRoundedRect(localX(rangeRect.X + 7.0f), localY(rangeRect.Y),
                                                   (rangeRect.Width - 14.0f) * scale, 2.0f * scale, scale, scale,
                                                   Rgb(pal::Accent, 82)));
    }

    // Grid lines and y-axis labels.
    std::wstring lastLabelText;
    const float plotWidth = geom.plotRight - geom.plotLeft;
    for (int k = 0; k <= 4; ++k) {
        const float frac = static_cast<float>(k) / 4.0f;
        const float y = barsBottom - geom.maxBarHeight * frac;
        if (k > 0) {
            scene.primitives.push_back(MakeRect(localX(geom.plotLeft), localY(y), plotWidth * scale, scale,
                                                Rgb(0x1B2840)));
        }
        const long long tickValue = std::llround(static_cast<double>(maxValue) * frac);
        const std::wstring label = std::to_wstring(tickValue);
        if (label != lastLabelText) {
            scene.axisLabels.push_back(ChartAxisLabel{RectF(geom.plotLeft - 50.0f, y - 9.0f, 40.0f, 18.0f), label});
            lastLabelText = label;
        }
    }

    // Bars.
    const float eased = model.easedProgress;
    const int bottomPx = static_cast<int>(std::lround(barsBottom * scale));
    const int baselineHeight = std::max(1, static_cast<int>(std::lround(1.2f * scale)));
    const int barWPx = bars.barPx;
    const int maxHeightPx = std::max(2, bottomPx - static_cast<int>(std::lround(geom.barTopLimit * scale)));
    const bool roundedBars = (model.cornerStyle == BarCornerStyle::Rounded) && !bars.dense;
    const int radiusPx = roundedBars && barWPx >= 3
                             ? std::clamp(static_cast<int>(std::lround(
                                              std::min(bars.BarWidthLogical() * 0.36f, 3.6f) * scale)),
                                          1, barWPx / 2)
                             : 0;
    const int bandPx = radiusPx > 0
                           ? std::min(radiusPx, std::max(1, static_cast<int>(std::lround(2.5f * scale))))
                           : 0;
    const bool thinBars = bars.barPx <= 2;
    const float originXPx = static_cast<float>(originX);
    const float originYPx = static_cast<float>(originY);

    for (int i = 0; i < n; ++i) {
        float value = 0.0f;
        if (model.animFrom && model.animTo && i < static_cast<int>(model.animFrom->size()) &&
            i < static_cast<int>(model.animTo->size())) {
            const float from = (*model.animFrom)[static_cast<std::size_t>(i)];
            const float to = (*model.animTo)[static_cast<std::size_t>(i)];
            value = from + (to - from) * eased;
        } else if (model.data) {
            value = static_cast<float>((*model.data)[static_cast<std::size_t>(i)]);
        }
        value = std::max(0.0f, value);

        Color topColor;
        Color bottomColor;
        const bool highlighted = HighlightForIndex(model, i, topColor, bottomColor);
        const bool inRange = (i >= rangeL && i <= rangeR);
        const unsigned char verifyMark = (model.verifyMarks && i < static_cast<int>(model.verifyMarks->size()))
                                             ? (*model.verifyMarks)[static_cast<std::size_t>(i)]
                                             : 0;
        const bool verified = verifyMark != 0;
        if (!highlighted) {
            if (verifyMark == 2) {
                topColor = Rgb(pal::BarWrongTop);
                bottomColor = Rgb(pal::BarWrongBottom);
            } else if (verifyMark == 1) {
                topColor = Rgb(pal::BarTealTop);
                bottomColor = Rgb(pal::BarTealBottom);
            } else if (inRange) {
                topColor = Rgb(pal::BarBlueTop);
                bottomColor = Rgb(pal::BarBlueBottom);
            } else {
                topColor = Rgb(pal::BarDimTop);
                bottomColor = Rgb(pal::BarDimBottom);
            }
        }

        float height = (value / maxValue) * geom.maxBarHeight;
        const float minHeightLogical =
            thinBars ? (value > 0.0f ? 1.0f / scale : 0.0f) : (value > 0.0f ? 3.0f : 1.5f);
        height = std::clamp(height, minHeightLogical, geom.maxBarHeight);
        const int minHeightPx = thinBars ? 0 : 2;
        const float exactHeightPx =
            std::clamp(height * scale, static_cast<float>(minHeightPx), static_cast<float>(maxHeightPx));
        const int heightPx = std::clamp(static_cast<int>(std::lround(exactHeightPx)), minHeightPx, maxHeightPx);
        const int barTopPx = bottomPx - heightPx;
        const float leftPx = bars.LeftPx(i);
        int drawBarWidthPx = barWPx;
        if (bars.dense) {
            const int leftIntPx = static_cast<int>(leftPx);
            const int rightPx = static_cast<int>(bars.RightPx(i));
            drawBarWidthPx = std::max(1, rightPx - leftIntPx);
        }

        const Color body = Mix(topColor, bottomColor, 0.42f);
        if (roundedBars && radiusPx > 0) {
            if (heightPx > 0) {
                ChartPrimitive bar = MakeRoundedRect(leftPx - originXPx, static_cast<float>(barTopPx) - originYPx,
                                                     static_cast<float>(drawBarWidthPx),
                                                     static_cast<float>(heightPx), static_cast<float>(radiusPx),
                                                     0.0f, body);
                if (heightPx > radiusPx + 3) {
                    bar.capHeight = static_cast<float>(bandPx);
                    ToRgba(Lighten(body, 0.20f), bar.capColor);
                }
                scene.primitives.push_back(bar);
            }
        } else if (thinBars) {
            if (exactHeightPx > 0.001f) {
                // Fractional height: the shader anti-aliases the top edge.
                scene.primitives.push_back(MakeRect(leftPx - originXPx,
                                                    static_cast<float>(bottomPx) - originYPx - exactHeightPx,
                                                    static_cast<float>(drawBarWidthPx), exactHeightPx, body));
            }
        } else {
            ChartPrimitive bar =
                MakeRect(leftPx - originXPx, static_cast<float>(barTopPx) - originYPx,
                         static_cast<float>(drawBarWidthPx), static_cast<float>(heightPx), body);
            if (heightPx > 9) {
                const int capPx = std::clamp(
                    static_cast<int>(std::lround(std::min(3.0f, height * 0.3f) * scale)), 1,
                    std::min(5, heightPx));
                bar.capHeight = static_cast<float>(capPx);
                ToRgba(Lighten(body, 0.20f), bar.capColor);
            }
            scene.primitives.push_back(bar);
        }

        if (geom.showValues) {
            const Color labelColor = highlighted ? Lighten(topColor, 0.15f)
                                     : verifyMark == 2 ? Rgb(0xFFB9B9)
                                     : verified ? Rgb(0x9CEEE5)
                                     : inRange ? Rgb(0xBACAE5)
                                               : Rgb(0x5C6D8D);
            const float centerLogical = bars.CenterLogical(i);
            scene.valueLabels.push_back(ChartValueLabel{
                RectF(centerLogical - 20.0f, static_cast<float>(barTopPx) / scale - 18.0f, 40.0f, 15.0f),
                labelColor, std::to_wstring(static_cast<long long>(std::llround(value)))});
        }
    }

    // Baseline.
    scene.primitives.push_back(
        MakeRect(std::floor(plotLeftPx) - originXPx, static_cast<float>(bottomPx) - originYPx,
                 std::ceil(plotWidth * scale), static_cast<float>(baselineHeight), Rgb(0x2E4062)));

    // Highlight markers in the top lane, over the snapped bar centres.
    if (model.hasActiveStep) {
        const int indices[2] = {model.activeStep.i, model.activeStep.j};
        int drawn[2] = {-1, -1};
        int drawnCount = 0;
        for (int k = 0; k < 2; ++k) {
            const int idx = indices[k];
            if (idx < 0 || idx >= n) continue;
            Color topColor, bottomColor;
            if (!HighlightForIndex(model, idx, topColor, bottomColor)) continue;
            bool duplicate = false;
            for (int d = 0; d < drawnCount; ++d) duplicate = duplicate || (drawn[d] == idx);
            if (duplicate) continue;
            drawn[drawnCount++] = idx;
            const float cx = localX(bars.CenterLogical(idx));
            scene.primitives.push_back(MakeTriangleDown(cx - 4.6f * scale, localY(geom.laneTop + 2.0f),
                                                        9.2f * scale, 9.5f * scale, topColor));
        }
    }

    // Index ruler labels and tick marks.
    const int candidates[] = {1, 2, 4, 5, 8, 10, 16, 20, 25, 40, 50, 100};
    int tickStep = 100;
    for (int c : candidates) {
        if (bars.StepLogical() * static_cast<float>(c) >= 30.0f) {
            tickStep = c;
            break;
        }
    }
    std::vector<int> ticks;
    for (int i = 0; i < n; i += tickStep) ticks.push_back(i);
    if (ticks.empty() || ticks.back() != n - 1) {
        const int last = ticks.empty() ? 0 : ticks.back();
        if (static_cast<float>(n - 1 - last) * bars.StepLogical() >= 27.0f) ticks.push_back(n - 1);
    }
    const int tickTopPx = bottomPx + baselineHeight + static_cast<int>(std::lround(2.0f * scale));
    const int tickHeightPx = std::max(2, static_cast<int>(std::lround(3.0f * scale)));
    for (int idx : ticks) {
        const float cx = bars.CenterLogical(idx);
        Color color = (idx >= rangeL && idx <= rangeR) ? Rgb(0x8EA4CD) : Rgb(0x536584);
        if (model.hasActiveStep && (idx == model.activeStep.i || idx == model.activeStep.j)) {
            color = Lighten(model.opColor, 0.1f);
        }
        scene.indexTicks.push_back(ChartIndexTick{
            idx, RectF(cx - 18.0f, barsBottom + 7.0f, 36.0f, 16.0f), color});
        const int xPx = static_cast<int>(std::lround(bars.CenterXPx(idx)));
        scene.primitives.push_back(MakeRect(static_cast<float>(xPx - originX),
                                            static_cast<float>(tickTopPx - originY), 1.0f,
                                            static_cast<float>(tickHeightPx), Rgb(0x2E4062)));
    }

    return scene;
}

}  // namespace vs::ui
