#include "ui/panels/chart_panel.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "ui/core/chart_metrics.h"
#include "ui/panels/chart_scene.h"
#include "ui/vulkan/chart_renderer.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {

Gdiplus::Color PrimitiveColor(const float rgba[4]) {
    auto channel = [](float value) {
        return static_cast<unsigned char>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    };
    return Gdiplus::Color(channel(rgba[3]), channel(rgba[0]), channel(rgba[1]), channel(rgba[2]));
}

void FillPrimitive(Graphics& g, const ChartPrimitive& p) {
    if (p.width <= 0.0f || p.height <= 0.0f) return;
    const Color color = PrimitiveColor(p.color);
    const Color capColor = PrimitiveColor(p.capColor);

    if (p.shape == ChartPrimitive::Shape::TriangleDown) {
        PointF points[3] = {{p.x, p.y},
                            {p.x + p.width, p.y},
                            {p.x + p.width * 0.5f, p.y + p.height}};
        SolidBrush brush(color);
        g.FillPolygon(&brush, points, 3);
        return;
    }

    const float w = p.width;
    const float h = p.height;
    const float maxRadius = std::min(w, h) * 0.5f;
    const float rt = std::clamp(p.radiusTop, 0.0f, maxRadius);
    const float rb = std::clamp(p.radiusBottom, 0.0f, maxRadius);
    if (rt <= 0.01f && rb <= 0.01f) {
        SolidBrush body(color);
        g.FillRectangle(&body, RectF(p.x, p.y, w, h));
        if (p.capHeight > 0.0f) {
            SolidBrush cap(capColor);
            g.FillRectangle(&cap, RectF(p.x, p.y, w, std::min(p.capHeight, h)));
        }
        return;
    }

    GraphicsPath path;
    const float dt = rt * 2.0f;
    const float db = rb * 2.0f;
    path.AddLine(p.x, p.y + h - rb, p.x, p.y + rt);
    if (rt > 0.0f) path.AddArc(p.x, p.y, dt, dt, 180.0f, 90.0f);
    path.AddLine(p.x + rt, p.y, p.x + w - rt, p.y);
    if (rt > 0.0f) path.AddArc(p.x + w - dt, p.y, dt, dt, 270.0f, 90.0f);
    path.AddLine(p.x + w, p.y + rt, p.x + w, p.y + h - rb);
    if (rb > 0.0f) path.AddArc(p.x + w - db, p.y + h - db, db, db, 0.0f, 90.0f);
    path.AddLine(p.x + w - rb, p.y + h, p.x + rb, p.y + h);
    if (rb > 0.0f) path.AddArc(p.x, p.y + h - db, db, db, 90.0f, 90.0f);
    path.CloseFigure();

    SolidBrush body(color);
    g.FillPath(&body, &path);
    if (p.capHeight > 0.0f) {
        const GraphicsState state = g.Save();
        g.SetClip(&path);
        SolidBrush cap(capColor);
        g.FillRectangle(&cap, RectF(p.x, p.y, w, std::min(p.capHeight, h)));
        g.Restore(state);
    }
}

// GDI+ fallback for the chart primitives (used when Vulkan is unavailable).
void RenderSceneGdi(Graphics& g, const ChartScene& scene) {
    const GraphicsState state = g.Save();
    g.ResetTransform();
    g.SetPageUnit(UnitPixel);
    g.TranslateTransform(static_cast<float>(scene.originX), static_cast<float>(scene.originY));
    const SmoothingMode savedSmoothing = g.GetSmoothingMode();
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    for (const ChartPrimitive& primitive : scene.primitives) {
        FillPrimitive(g, primitive);
    }
    g.SetSmoothingMode(savedSmoothing);
    g.Restore(state);
}

std::wstring StateBadgeText(PlayState state) {
    switch (state) {
        case PlayState::Idle:      return L"就绪";
        case PlayState::Playing:   return L"运行中";
        case PlayState::Paused:    return L"已暂停";
        case PlayState::Completed: return L"已完成";
        case PlayState::Error:     return L"执行出错";
    }
    return L"就绪";
}

}  // namespace

ChartPanel::ChartPanel() {
    roundedCornerButton_.SetLabel(L"圆角");
    squareCornerButton_.SetLabel(L"方角");
    AddButton(roundedCornerButton_);
    AddButton(squareCornerButton_);
}

ChartPanel::~ChartPanel() = default;

void ChartPanel::Update(const UiRenderContext& ctx) {
    const UiLayout& layout = *ctx.layout;
    const BarCornerStyle style = ctx.model->chart.cornerStyle;
    roundedCornerButton_.SetBounds(layout.barStyleRounded);
    roundedCornerButton_.SetSelected(style == BarCornerStyle::Rounded);
    squareCornerButton_.SetBounds(layout.barStyleSquare);
    squareCornerButton_.SetSelected(style == BarCornerStyle::Square);
    UpdateButtons(ctx);
}

void ChartPanel::RenderChartLayer(const UiRenderContext& ctx, const ChartScene& scene) const {
    if (!vulkanInitAttempted_) {
        vulkanInitAttempted_ = true;
        vulkan_ = std::make_unique<VulkanChartRenderer>();
        if (vulkan_->Initialize()) {
            const std::string message = std::string("[VisualSort] Vulkan chart renderer: ") +
                                        (vulkan_->AdapterName() ? vulkan_->AdapterName() : "unknown") + "\n";
            OutputDebugStringA(message.c_str());
        } else {
            vulkan_.reset();
            OutputDebugStringA("[VisualSort] Vulkan unavailable; chart panel uses GDI+ fallback\n");
        }
    }

    Graphics& g = ctx.g;
    if (vulkan_ && vulkan_->Available()) {
        HDC target = g.GetHDC();
        if (target) {
            const bool rendered = vulkan_->Render(scene.primitives, scene.pixelWidth, scene.pixelHeight,
                                                  target, scene.originX, scene.originY);
            g.ReleaseHDC(target);
            if (rendered) return;
        }
        vulkan_.reset();
    }
    RenderSceneGdi(g, scene);
}

void ChartPanel::RenderContent(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const RectF& card = bounds_;
    const UiLayout& layout = *ctx.layout;
    const ChartModel& model = ctx.model->chart;
    const int n = model.data ? static_cast<int>(model.data->size()) : 0;
    const float left = card.X + 20.0f;
    const float right = card.GetRight() - 20.0f;
    const float top = card.Y;
    if (std::fabs(card.Width - lastChipCardW_) > 0.25f ||
        std::fabs(card.Height - lastChipCardH_) > 0.25f) {
        lastChipCardW_ = card.Width;
        lastChipCardH_ = card.Height;
        chipRectsValid_ = false;
        stickyChip_ = -1;
        stickyChipHit_ = RectF();
        chipAnimInitialized_ = false;
        chipAnimating_ = false;
    }

    DrawTextInRect(g, L"数组可视化", fonts.chartTitle, RectF(left, top + 10.0f, 160.0f, 28.0f),
                   Rgb(pal::Text), StringAlignmentNear, StringAlignmentCenter);

    struct ChipSpec {
        std::wstring text;
        Color fg;
        Color bg;
        Color border;
        Color dotColor;
        bool dot = true;
        float desired = 0.0f;
        float width = 0.0f;
    };
    const std::wstring chipN = L"N = " + std::to_wstring(n);
    const std::wstring chipRange = L"排序范围 [" + std::to_wstring(model.rangeL) + L", " +
                                   std::to_wstring(model.rangeR) + L"]";
    const std::wstring chipValue = L"数值范围 " + std::to_wstring(model.valueMin) + L" ~ " +
                                   std::to_wstring(model.valueMax);
    const std::wstring chipAlgo = L"当前算法 " + model.algorithmText;
    const std::wstring chipMode = L"生成模式 " + model.distributionText;
    ChipSpec chips[5] = {
        {chipN, Rgb(0xBAC9E6), Rgb(0x18253E), Rgb(0x2A3B5B), Rgb(pal::Accent), false, 0.0f, 0.0f},
        {chipRange, Rgb(pal::AccentBright), Rgb(pal::Accent, 24), Rgb(pal::Accent, 80), Rgb(pal::Accent), true,
         0.0f, 0.0f},
        {chipValue, Rgb(0xF0D5A0), Rgb(pal::Amber, 20), Rgb(pal::Amber, 72), Rgb(pal::Amber), true, 0.0f, 0.0f},
        {chipAlgo, Rgb(pal::AccentBright), Rgb(pal::Accent, 24), Rgb(pal::Accent, 80), Rgb(pal::Accent), true,
         0.0f, 0.0f},
        {chipMode, Rgb(0xA6ECE3), Rgb(pal::Teal, 22), Rgb(pal::Teal, 74), Rgb(pal::Teal), true, 0.0f, 0.0f},
    };
    for (ChipSpec& chip : chips) {
        chip.desired = MeasureTextWidth(g, chip.text, fonts.chip) + 20.0f + (chip.dot ? 12.0f : 0.0f);
        chip.width = chip.desired;
    }

    constexpr float kChipGap = 8.0f;
    constexpr float kCollapsedW = 22.0f;  // minimum chip width: one dot capsule
    const float chipXStart = left + MeasureTextWidth(g, L"数组可视化", fonts.chartTitle) + 14.0f;
    const float chipLimit = layout.barStyleRounded.X - 3.0f - 36.0f - 10.0f;
    const float chipAvail = std::max(0.0f, chipLimit - chipXStart);

    auto unionRect = [](const RectF& a, const RectF& b) {
        if (a.Width <= 0.0f) return b;
        if (b.Width <= 0.0f) return a;
        const float x0 = std::min(a.X, b.X);
        const float y0 = std::min(a.Y, b.Y);
        const float x1 = std::max(a.GetRight(), b.GetRight());
        const float y1 = std::max(a.GetBottom(), b.GetBottom());
        return RectF(x0, y0, x1 - x0, y1 - y0);
    };

    // Hit-test against the rectangles from the previous frame and a sticky hit
    // region so hover stays stable while chips expand/collapse/reflow.
    int hoveredInfo = -1;
    RectF hoverTriggerRect;
    if (chipRectsValid_ && stickyChip_ >= 2 && ctx.IsHover(stickyChipHit_)) {
        hoveredInfo = stickyChip_;
        hoverTriggerRect = stickyChipHit_;
    } else if (chipRectsValid_) {
        for (int i = 2; i < 5; ++i) {
            if (ctx.IsHover(lastChipRects_[i])) {
                hoveredInfo = i;
                hoverTriggerRect = lastChipRects_[i];
                break;
            }
        }
    }

    float targetWidths[5];
    float chipTotal = kChipGap * 4.0f;
    for (int i = 0; i < 5; ++i) {
        targetWidths[i] = chips[i].desired;
        chipTotal += targetWidths[i];
    }
    if (chipTotal > chipAvail + 0.5f) {
        // Adaptive widths: shrink non-hovered metadata capsules down to the
        // minimum dot width first, then squeeze range / N / hovered capsule.
        // Any width between min and full simply shows fewer text characters.
        auto shrinkChip = [&](int index) {
            if (chipTotal <= chipAvail + 0.5f) return;
            const float floorWidth = std::min(targetWidths[index], kCollapsedW);
            const float reduce = std::min(targetWidths[index] - floorWidth, chipTotal - chipAvail);
            if (reduce > 0.0f) {
                targetWidths[index] -= reduce;
                chipTotal -= reduce;
            }
        };
        for (int i = 4; i >= 2; --i) {
            if (i != hoveredInfo) shrinkChip(i);
        }
        shrinkChip(1);
        shrinkChip(0);
        if (hoveredInfo >= 2) shrinkChip(hoveredInfo);
    }

    // Smoothly animate rendered widths towards the computed target widths.
    const auto now = std::chrono::steady_clock::now();
    const bool wasAnimating = chipAnimating_;
    double elapsed = 0.0;
    if (wasAnimating && chipAnimInitialized_) {
        elapsed = std::chrono::duration<double>(now - lastChipRenderTime_).count();
        elapsed = std::clamp(elapsed, 0.0, 0.05);
    }
    lastChipRenderTime_ = now;
    if (!chipAnimInitialized_) {
        for (int i = 0; i < 5; ++i) animatedChipWidths_[i] = targetWidths[i];
        chipAnimInitialized_ = true;
        chipAnimating_ = false;
    } else {
        const float blend = wasAnimating
                                ? (1.0f - std::exp(-static_cast<float>(elapsed) * 20.0f))
                                : 0.0f;
        bool stillAnimating = false;
        for (int i = 0; i < 5; ++i) {
            const float diff = targetWidths[i] - animatedChipWidths_[i];
            if (std::fabs(diff) <= 0.05f) {
                animatedChipWidths_[i] = targetWidths[i];
            } else {
                animatedChipWidths_[i] += diff * blend;
                if (std::fabs(targetWidths[i] - animatedChipWidths_[i]) <= 0.05f) {
                    animatedChipWidths_[i] = targetWidths[i];
                } else {
                    stillAnimating = true;
                }
            }
        }
        chipAnimating_ = stillAnimating;
    }

    const float ellipsisWidth = MeasureTextWidth(g, L"…", fonts.chip);
    float chipX = chipXStart;
    RectF hoveredChipRect;
    for (int i = 0; i < 5; ++i) {
        ChipSpec& chip = chips[i];
        const float chipWidth = animatedChipWidths_[i];
        if (chipWidth <= 0.5f) {
            lastChipRects_[i] = RectF(-1.0f, -1.0f, 0.0f, 0.0f);
            continue;
        }
        const float y = top + 15.0f;
        const RectF r(chipX, y, chipWidth, 22.0f);
        FillRoundedRect(g, r, 11.0f, chip.bg);
        DrawRoundedRect(g, r, 11.0f, chip.border, 1.0f);
        float tx = chipX + 10.0f;
        if (chip.dot) {
            FillCircle(g, chipX + 11.5f, y + 11.0f, 3.0f, chip.dotColor);
            tx += 10.0f;
        }
        const bool collapsed = chip.dot && chipWidth <= kCollapsedW + 0.5f;
        if (!collapsed) {
            const float textAvail = std::max(0.0f, chipWidth - (tx - chipX) - 8.0f);
            const bool needsEllipsis = chipWidth + 0.5f < chip.desired;
            if (textAvail > 0.5f && (!needsEllipsis || textAvail >= ellipsisWidth)) {
                DrawTextInRect(g, chip.text, fonts.chip, RectF(tx, y, textAvail, 22.0f), chip.fg,
                               StringAlignmentNear, StringAlignmentCenter, needsEllipsis);
            }
        }
        lastChipRects_[i] = r;
        if (i == hoveredInfo) hoveredChipRect = r;
        chipX += chipWidth + kChipGap;
    }
    if (hoveredInfo >= 2 && hoveredChipRect.Width > 0.0f) {
        // Remember the trigger dot/old rect together with the newly laid-out
        // expanded rect. This keeps the chip expanded even when reflow moves
        // its rect away from the original dot under a stationary pointer.
        stickyChip_ = hoveredInfo;
        stickyChipHit_ = unionRect(hoveredChipRect, hoverTriggerRect);
    } else {
        stickyChip_ = -1;
        stickyChipHit_ = RectF();
    }
    chipRectsValid_ = true;

    // Bar corner style toggle: 圆角 (rounded top corners, default) / 方角.
    {
        const RectF& rr = layout.barStyleRounded;
        const RectF& rs = layout.barStyleSquare;
        const RectF container(rr.X - 3.0f, rr.Y - 3.0f, (rs.GetRight() - rr.X) + 6.0f, rr.Height + 6.0f);
        FillRoundedRect(g, container, 9.0f, Rgb(0x0C1526));
        DrawRoundedRect(g, container, 9.0f, Rgb(0x1E2D49), 1.0f);
        DrawTextInRect(g, L"柱角", fonts.tiny, RectF(container.X - 36.0f, container.Y, 30.0f, container.Height),
                       Rgb(pal::TextMuted), StringAlignmentFar, StringAlignmentCenter);

        roundedCornerButton_.Render(ctx);
        squareCornerButton_.Render(ctx);
    }

    // State badge.
    std::wstring badgeText = StateBadgeText(model.state);
    Color badgeColor = Rgb(0xB6C4DE);
    if (model.state == PlayState::Playing) {
        badgeColor = Rgb(pal::Green);
    } else if (model.state == PlayState::Paused) {
        badgeColor = Rgb(pal::Amber);
    } else if (model.state == PlayState::Completed) {
        if (model.verifying) {
            badgeText = L"校验中";
            badgeColor = Rgb(pal::Teal);
        } else if (model.finalSorted) {
            badgeText = L"校验通过";
            badgeColor = Rgb(pal::Teal);
        } else {
            badgeText = L"校验失败";
            badgeColor = Rgb(pal::Red);
        }
    } else if (model.state == PlayState::Error) {
        badgeColor = Rgb(pal::Red);
    }
    if (model.generatorError) {
        badgeText = L"生成器出错";
        badgeColor = Rgb(pal::Red);
    }
    const float badgeW = MeasureTextWidth(g, badgeText, fonts.badge) + 32.0f;
    const RectF badge(right - badgeW, top + 14.0f, badgeW, 26.0f);
    FillRoundedRect(g, badge, 13.0f, WithAlpha(badgeColor, 26));
    DrawRoundedRect(g, badge, 13.0f, WithAlpha(badgeColor, 80), 1.0f);
    FillCircle(g, badge.X + 13.0f, badge.Y + 13.0f, 3.4f, badgeColor);
    DrawTextInRect(g, badgeText, fonts.badge, RectF(badge.X + 22.0f, badge.Y, badge.Width - 27.0f, badge.Height),
                   Lighten(badgeColor, 0.18f), StringAlignmentNear, StringAlignmentCenter);

    // Current operation strip.
    const RectF strip(left, top + 44.0f, card.Width - 40.0f, 30.0f);
    FillRoundedRect(g, strip, 8.0f, Rgb(0x0B1425));
    DrawRoundedRect(g, strip, 8.0f, Rgb(0x1D2B45), 1.0f);
    const Color opColor = model.opColor;
    FillCircle(g, strip.X + 15.0f, strip.Y + 15.0f, 6.5f, WithAlpha(opColor, 36));
    FillCircle(g, strip.X + 15.0f, strip.Y + 15.0f, 3.4f, opColor);
    const Color opTextColor = model.generatorError ? Rgb(0xFFB9B9)
                              : model.state == PlayState::Error ? Rgb(0xFFB9B9)
                              : model.state == PlayState::Completed ? Rgb(0xD9F4F0)
                                                                    : Rgb(0xD8E2F6);
    DrawTextInRect(g, model.opText, fonts.op, RectF(strip.X + 28.0f, strip.Y, strip.Width - 40.0f, strip.Height),
                   opTextColor, StringAlignmentNear, StringAlignmentCenter, true);

    // Legend.
    struct LegendItem {
        const wchar_t* label;
        Color color;
    };
    const LegendItem legend[5] = {{L"比较", Rgb(pal::Amber)},  {L"访问", Rgb(pal::Cyan)},
                                  {L"赋值", Rgb(pal::Violet)}, {L"交换", Rgb(pal::Green)},
                                  {L"校验", Rgb(pal::Teal)}};
    float legendX = right;
    const float legendY = top + 80.0f;
    for (int i = 4; i >= 0; --i) {
        const float tw = MeasureTextWidth(g, legend[i].label, fonts.legend);
        const float itemW = 9.0f + 5.0f + tw;
        legendX -= itemW;
        FillCircle(g, legendX + 4.0f, legendY + 9.0f, 3.6f, legend[i].color);
        DrawTextInRect(g, legend[i].label, fonts.legend, RectF(legendX + 12.0f, legendY, tw + 6.0f, 18.0f),
                       Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);
        legendX -= 16.0f;
    }

    if (n <= 0) return;

    const ChartScene scene = BuildChartScene(model, card, ctx.dpiScale);
    RenderChartLayer(ctx, scene);

    for (const ChartAxisLabel& label : scene.axisLabels) {
        DrawTextInRect(g, label.text, fonts.axis, label.rect, Rgb(0x677999), StringAlignmentFar,
                       StringAlignmentCenter);
    }
    for (const ChartValueLabel& label : scene.valueLabels) {
        DrawTextInRect(g, label.text, fonts.valueLabel, label.rect, label.color, StringAlignmentCenter,
                       StringAlignmentCenter);
    }
    for (const ChartIndexTick& tick : scene.indexTicks) {
        DrawTextInRect(g, std::to_wstring(tick.index), fonts.axis, tick.rect, tick.color, StringAlignmentCenter,
                       StringAlignmentNear);
    }
}

}  // namespace vs::ui
