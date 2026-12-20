#include "ui/panels/chart_panel.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "ui/core/chart_metrics.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {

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

ChartGeometry ComputeGeometry(const RectF& card, int n) {
    ChartGeometry c;
    const int count = std::max(1, n);
    c.plotLeft = card.X + 58.0f;
    c.plotRight = card.GetRight() - 20.0f;
    c.slotWidth = (c.plotRight - c.plotLeft) / static_cast<float>(count);
    c.showValues = count <= 30;
    c.laneTop = card.Y + 100.0f;
    c.barTopLimit = c.laneTop + 28.0f + (c.showValues ? 18.0f : 0.0f);
    c.barsBottom = card.GetBottom() - 38.0f;
    if (c.barsBottom - c.barTopLimit < 70.0f) c.barTopLimit = c.barsBottom - 70.0f;
    c.maxBarHeight = std::max(20.0f, c.barsBottom - c.barTopLimit);
    return c;
}

void FillTriangleDown(Graphics& g, float cx, float top, float halfWidth, float height, const Color& color) {
    PointF pts[3] = {{cx - halfWidth, top}, {cx + halfWidth, top}, {cx, top + height}};
    SolidBrush brush(color);
    g.FillPolygon(&brush, pts, 3);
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

ChartPanel::~ChartPanel() {
    ReleaseSprites();
}

void ChartPanel::ReleaseSprites() const {
    for (const CornerSprite& sprite : sprites_) {
        if (sprite.dc) {
            if (sprite.oldBitmap) SelectObject(sprite.dc, sprite.oldBitmap);
            if (sprite.bitmap) DeleteObject(sprite.bitmap);
            DeleteDC(sprite.dc);
        }
    }
    sprites_.clear();
    spriteBarWidth_ = 0;
    spriteRadius_ = 0;
    spriteBand_ = 0;
}

const ChartPanel::CornerSprite* ChartPanel::EnsureSprite(int barWidth, int radius, int band,
                                                         const Color& body, const Color& cap,
                                                         bool hasBand) const {
    if (barWidth <= 0 || radius <= 0) return nullptr;
    if (barWidth != spriteBarWidth_ || radius != spriteRadius_ || band != spriteBand_) {
        ReleaseSprites();
        spriteBarWidth_ = barWidth;
        spriteRadius_ = radius;
        spriteBand_ = band;
    }
    const unsigned key = body.GetValue();
    for (const CornerSprite& sprite : sprites_) {
        if (sprite.bodyArgb == key && sprite.hasBand == hasBand) return &sprite;
    }

    // Rounded top strip: width = bar width, height = corner radius. The bottom
    // edge of this strip is flat, so the batched body rectangles continue it
    // seamlessly. Drawn once per (bar width, radius, band, colour) and cached.
    const int w = barWidth;
    const int h = radius;
    Bitmap chrome(w, h, PixelFormat32bppPARGB);
    {
        Graphics cg(&chrome);
        cg.Clear(Color(0, 0, 0, 0));
        cg.SetSmoothingMode(SmoothingModeAntiAlias);
        cg.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        cg.SetPageUnit(UnitPixel);

        const float W = static_cast<float>(w);
        const float H = static_cast<float>(h);
        const float r = static_cast<float>(std::min(radius, barWidth / 2));
        const float d = r * 2.0f;
        GraphicsPath path;
        path.AddLine(0.0f, H, 0.0f, r);
        path.AddArc(0.0f, 0.0f, d, d, 180.0f, 90.0f);
        path.AddArc(W - d, 0.0f, d, d, 270.0f, 90.0f);
        path.AddLine(W, r, W, H);
        path.CloseFigure();

        SolidBrush bodyBrush(body);
        cg.FillPath(&bodyBrush, &path);
        if (hasBand && band > 0) {
            cg.SetClip(&path);
            SolidBrush capBrush(cap);
            cg.FillRectangle(&capBrush, 0.0f, 0.0f, W, static_cast<float>(std::min(band, h)));
            cg.ResetClip();
        }
    }

    CornerSprite sprite;
    sprite.width = w;
    sprite.height = h;
    sprite.bodyArgb = key;
    sprite.hasBand = hasBand;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    sprite.dc = CreateCompatibleDC(screen);
    void* bits = nullptr;
    sprite.bitmap = CreateDIBSection(sprite.dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    sprite.oldBitmap = SelectObject(sprite.dc, sprite.bitmap);
    if (bits) {
        BitmapData data{};
        Rect lockRect(0, 0, w, h);
        if (chrome.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppPARGB, &data) == Ok) {
            const int dstStride = w * 4;
            for (int y = 0; y < h; ++y) {
                std::memcpy(static_cast<unsigned char*>(bits) + static_cast<std::size_t>(y) * dstStride,
                            static_cast<const unsigned char*>(data.Scan0) +
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(data.Stride),
                            static_cast<std::size_t>(dstStride));
            }
            chrome.UnlockBits(&data);
        } else {
            std::memset(bits, 0, static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
        }
    }
    sprites_.push_back(sprite);
    return &sprites_.back();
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

        auto drawSegment = [&](const RectF& r, const wchar_t* label, bool selected, ButtonId id) {
            const bool hover = ctx.IsHover(r);
            const bool pressed = ctx.IsPressed(r, id);
            if (selected) {
                FillRoundedRect(g, r, 6.0f, Rgb(0x30498B));
                DrawRoundedRect(g, r, 6.0f, Rgb(0x5E80E2, 220), 1.0f);
            } else {
                FillRoundedRect(g, r, 6.0f, pressed ? Rgb(0x14203A) : (hover ? Rgb(0x182744) : Rgb(0x0F1A2E)));
                DrawRoundedRect(g, r, 6.0f, hover ? Rgb(0x344970) : Rgb(0x22314D), 1.0f);
            }
            DrawTextCentered(g, label, fonts.smallBold, r.X + r.Width * 0.5f, r.Y + r.Height * 0.5f,
                             selected ? Color(248, 250, 255) : (hover ? Rgb(0xD9E3F7) : Rgb(0x8FA0BF)));
        };
        drawSegment(rr, L"圆角", model.cornerStyle == BarCornerStyle::Rounded, ButtonId::BarStyleRounded);
        drawSegment(rs, L"方角", model.cornerStyle == BarCornerStyle::Square, ButtonId::BarStyleSquare);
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
    const ChartGeometry geom = ComputeGeometry(card, n);
    // Uniform integer bar widths + constant integer gaps (shared with hover hit-testing).
    const ChartBarLayout bars = ComputeChartBarLayout(geom.plotLeft, geom.plotRight, n, ctx.dpiScale);
    const float maxValue = std::max(1.0f, model.maxValue);
    const float barsBottom = geom.barsBottom;
    const float scale = bars.scale;
    const float plotLeftPx = geom.plotLeft * scale;

    // Range backdrop spans exactly the bars of [rangeL, rangeR].
    const int rangeL = std::clamp(model.rangeL, 0, n - 1);
    const int rangeR = std::clamp(model.rangeR, rangeL, n - 1);
    const float rangeX0 = bars.LeftLogical(rangeL);
    const float rangeX1 = bars.RightLogical(rangeR);
    const RectF rangeRect(rangeX0, geom.laneTop, std::max(2.0f, rangeX1 - rangeX0),
                          barsBottom + 4.0f - geom.laneTop);
    if (rangeL != 0 || rangeR != n - 1) {
        // Opaque tinted rectangle (no alpha blending over the full plot area).
        SolidBrush rangeBrush(Rgb(0x14203A));
        g.FillRectangle(&rangeBrush, rangeRect);
    }
    if (rangeRect.Width > 18.0f) {
        FillRoundedRect(g, RectF(rangeRect.X + 7.0f, rangeRect.Y, rangeRect.Width - 14.0f, 2.0f), 1.0f,
                        Rgb(pal::Accent, 82));
    }

    // Grid and y-axis labels. Axis-aligned rules are drawn as filled rectangles:
    // GDI+ anti-aliased pens are an order of magnitude slower for long lines.
    std::wstring lastLabelText;
    const float plotWidth = geom.plotRight - geom.plotLeft;
    for (int k = 0; k <= 4; ++k) {
        const float frac = static_cast<float>(k) / 4.0f;
        const float y = barsBottom - geom.maxBarHeight * frac;
        if (k > 0) {
            SolidBrush gridBrush(Rgb(0x1B2840));
            g.FillRectangle(&gridBrush, geom.plotLeft, y, plotWidth, 1.0f);
        }
        const long long tickValue = std::llround(static_cast<double>(maxValue) * frac);
        const std::wstring label = std::to_wstring(tickValue);
        if (label != lastLabelText) {
            DrawTextInRect(g, label, fonts.axis, RectF(geom.plotLeft - 50.0f, y - 9.0f, 40.0f, 18.0f),
                           Rgb(0x677999), StringAlignmentFar, StringAlignmentCenter);
            lastLabelText = label;
        }
    }

    // Bars use a constant integer pitch: barWPx (constant width) + bars.gapPx
    // (constant gap). The whole pattern is centred in the plot area, so bars
    // and gaps stay strictly uniform even at N = 200.
    const float eased = model.easedProgress;
    const int bottomPx = static_cast<int>(std::lround(barsBottom * scale));
    const int baselineHeight = std::max(1, static_cast<int>(std::lround(1.2f * scale)));
    const int barWPx = bars.barPx;
    const int maxHeightPx = std::max(2, bottomPx - static_cast<int>(std::lround(geom.barTopLimit * scale)));
    const bool roundedBars = (model.cornerStyle == BarCornerStyle::Rounded) && !bars.dense;
    const int radiusPx = roundedBars && barWPx >= 3
                             ? std::clamp(static_cast<int>(std::lround(std::min(bars.BarWidthLogical() * 0.36f, 3.6f) * scale)),
                                          1, barWPx / 2)
                             : 0;
    const int bandPx = radiusPx > 0
                           ? std::min(radiusPx, std::max(1, static_cast<int>(std::lround(2.5f * scale))))
                           : 0;

    // Pre-bake every palette colour used during playback so first appearance
    // of a highlight / sorted bar never triggers a one-off sprite creation
    // hitch in the middle of the animation.
    if (roundedBars && radiusPx > 0) {
        static const unsigned kTopColors[] = {
            pal::BarBlueTop, pal::BarTealTop, pal::BarDimTop, 0xFFD166, 0xFF9F5A,
            0x5FDBFF,        0xD6A2FF,       0x5DE795,       pal::BarWrongTop,
        };
        static const unsigned kBottomColors[] = {
            pal::BarBlueBottom, pal::BarTealBottom, pal::BarDimBottom,
        };
        for (int c = 0; c < static_cast<int>(sizeof(kTopColors) / sizeof(kTopColors[0])); ++c) {
            const Color top = Rgb(kTopColors[c]);
            const Color bottom = c < 3 ? Rgb(kBottomColors[c]) : Darken(top, 0.24f);
            const Color body = Mix(top, bottom, 0.42f);
            const Color cap = Lighten(body, 0.20f);
            EnsureSprite(barWPx, radiusPx, bandPx, body, cap, false);
            EnsureSprite(barWPx, radiusPx, bandPx, body, cap, true);
        }
    }

    // Batch pixel rectangles by fill colour and paint them with FillRectangles():
    // one GDI+ call per colour instead of two FillRectangle calls per bar.
    struct RectBatch {
        Color color;
        std::vector<Rect> rects;
    };
    struct FloatRectBatch {
        Color color;
        std::vector<RectF> rects;
    };
    std::vector<RectBatch> bodyBatches;
    std::vector<RectBatch> capBatches;
    std::vector<FloatRectBatch> aaBatches;
    bodyBatches.reserve(8);
    capBatches.reserve(8);
    aaBatches.reserve(8);
    const bool thinBars = bars.barPx <= 2;
    auto addRect = [](std::vector<RectBatch>& batches, const Color& color, const Rect& rect) {
        for (RectBatch& batch : batches) {
            if (batch.color.GetValue() == color.GetValue()) {
                batch.rects.push_back(rect);
                return;
            }
        }
        RectBatch batch;
        batch.color = color;
        batch.rects.reserve(64);
        batch.rects.push_back(rect);
        batches.push_back(std::move(batch));
    };
    auto addFloatRect = [](std::vector<FloatRectBatch>& batches, const Color& color, const RectF& rect) {
        for (FloatRectBatch& batch : batches) {
            if (batch.color.GetValue() == color.GetValue()) {
                batch.rects.push_back(rect);
                return;
            }
        }
        FloatRectBatch batch;
        batch.color = color;
        batch.rects.reserve(64);
        batch.rects.push_back(rect);
        batches.push_back(std::move(batch));
    };

    struct ValueLabel {
        RectF rect;
        Color color;
        std::wstring text;
    };
    std::vector<ValueLabel> valueLabels;
    if (geom.showValues) valueLabels.reserve(static_cast<std::size_t>(n));

    // Rounded style: the top `radiusPx` rows are drawn from cached rounded
    // sprites (per colour), while the body below is filled as a plain rectangle.
    struct SpriteDraw {
        int left;
        int top;
        int height;
        Color body;
        bool hasBand;
    };
    std::vector<SpriteDraw> spriteDraws;
    if (roundedBars && radiusPx > 0) spriteDraws.reserve(static_cast<std::size_t>(n));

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
        // Low-density charts keep a comfortable 3px minimum so short bars stay
        // legible. Thin bars (1-2px columns, e.g. N = 500 / 1000) use a single
        // device pixel instead so small values do not form a flat plateau.
        const float minHeightLogical =
            thinBars ? (value > 0.0f ? 1.0f / scale : 0.0f)
                     : (value > 0.0f ? 3.0f : 1.5f);
        height = std::clamp(height, minHeightLogical, geom.maxBarHeight);
        const int minHeightPx = thinBars ? 0 : 2;
        const float exactHeightPx =
            std::clamp(height * scale, static_cast<float>(minHeightPx), static_cast<float>(maxHeightPx));
        const int heightPx =
            std::clamp(static_cast<int>(std::lround(exactHeightPx)), minHeightPx, maxHeightPx);
        const int barTopPx = bottomPx - heightPx;
        const int leftPx = static_cast<int>(std::lround(bars.LeftPx(i)));
        const int drawBarWidthPx = barWPx;

        const Color body = Mix(topColor, bottomColor, 0.42f);
        if (roundedBars && radiusPx > 0) {
            const int cornerH = std::min(radiusPx, heightPx);
            if (heightPx > cornerH) {
                addRect(bodyBatches, body, Rect(leftPx, barTopPx + cornerH, drawBarWidthPx, heightPx - cornerH));
            }
            const bool hasBand = (heightPx > radiusPx + 3);
            spriteDraws.push_back(SpriteDraw{leftPx, barTopPx, cornerH, body, hasBand});
        } else if (thinBars) {
            // Fractional-height bars filled as an anti-aliased path smooth the
            // stepped top edge of dense / medium-density charts.
            const float top = static_cast<float>(bottomPx) - exactHeightPx;
            addFloatRect(aaBatches, body,
                         RectF(static_cast<float>(leftPx), top, static_cast<float>(drawBarWidthPx),
                               exactHeightPx));
        } else {
            addRect(bodyBatches, body, Rect(leftPx, barTopPx, drawBarWidthPx, heightPx));
            if (heightPx > 9) {
                const int capPx = std::clamp(
                    static_cast<int>(std::lround(std::min(3.0f, height * 0.3f) * scale)), 1,
                    std::min(5, heightPx));
                addRect(capBatches, Lighten(body, 0.2f), Rect(leftPx, barTopPx, drawBarWidthPx, capPx));
            }
        }

        if (geom.showValues) {
            const Color labelColor = highlighted ? Lighten(topColor, 0.15f)
                                     : verifyMark == 2 ? Rgb(0xFFB9B9)
                                     : verified ? Rgb(0x9CEEE5)
                                     : inRange ? Rgb(0xBACAE5)
                                               : Rgb(0x5C6D8D);
            const float centerLogical = bars.CenterLogical(i);
            valueLabels.push_back(ValueLabel{
                RectF(centerLogical - 20.0f, static_cast<float>(barTopPx) / scale - 18.0f, 40.0f, 15.0f),
                labelColor, std::to_wstring(static_cast<long long>(std::llround(value)))});
        }
    }

    // Draw the bars in device pixels (identity transform) so GDI+ integer
    // rectangle filling is exact on every DPI scale. Smoothing is disabled as
    // axis-aligned opaque rectangles do not need antialiasing.
    {
        const GraphicsState barState = g.Save();
        g.ResetTransform();
        g.SetPageUnit(UnitPixel);
        const SmoothingMode savedSmoothing = g.GetSmoothingMode();
        g.SetSmoothingMode(SmoothingModeNone);
        for (const RectBatch& batch : bodyBatches) {
            SolidBrush brush(batch.color);
            g.FillRectangles(&brush, batch.rects.data(), static_cast<INT>(batch.rects.size()));
        }
        for (const RectBatch& batch : capBatches) {
            SolidBrush brush(batch.color);
            g.FillRectangles(&brush, batch.rects.data(), static_cast<INT>(batch.rects.size()));
        }
        if (!aaBatches.empty()) {
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            for (const FloatRectBatch& batch : aaBatches) {
                GraphicsPath path;
                path.SetFillMode(FillModeWinding);
                for (const RectF& rect : batch.rects) path.AddRectangle(rect);
                SolidBrush brush(batch.color);
                g.FillPath(&brush, &path);
            }
            g.SetSmoothingMode(SmoothingModeNone);
        }
        // Baseline in device pixels, aligned with the snapped bar bottoms.
        SolidBrush baseBrush(Rgb(0x2E4062));
        g.FillRectangle(&baseBrush, Rect(static_cast<int>(std::floor(plotLeftPx)), bottomPx,
                                         static_cast<int>(std::ceil(plotWidth * scale)), baselineHeight));
        g.SetSmoothingMode(savedSmoothing);
        g.Restore(barState);
    }

    // Composite cached rounded top strips over the body rectangles.
    if (!spriteDraws.empty()) {
        struct ResolvedSprite {
            const CornerSprite* sprite;
            int left;
            int top;
            int height;
        };
        std::vector<ResolvedSprite> resolved;
        resolved.reserve(spriteDraws.size());
        for (const SpriteDraw& draw : spriteDraws) {
            const CornerSprite* sprite = EnsureSprite(barWPx, radiusPx, bandPx, draw.body,
                                                       Lighten(draw.body, 0.2f), draw.hasBand);
            if (sprite && sprite->dc) resolved.push_back(ResolvedSprite{sprite, draw.left, draw.top, draw.height});
        }
        if (!resolved.empty()) {
            HDC target = g.GetHDC();
            if (target) {
                BLENDFUNCTION blend{};
                blend.BlendOp = AC_SRC_OVER;
                blend.SourceConstantAlpha = 255;
                blend.AlphaFormat = AC_SRC_ALPHA;
                for (const ResolvedSprite& entry : resolved) {
                    AlphaBlend(target, entry.left, entry.top, entry.sprite->width, entry.height, entry.sprite->dc,
                               0, 0, entry.sprite->width, entry.height, blend);
                }
                g.ReleaseHDC(target);
            }
        }
    }

    for (const ValueLabel& label : valueLabels) {
        DrawTextInRect(g, label.text, fonts.valueLabel, label.rect, label.color, StringAlignmentCenter,
                       StringAlignmentCenter);
    }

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
            FillTriangleDown(g, bars.CenterLogical(idx), geom.laneTop + 2.0f, 4.6f, 9.5f, topColor);
        }
    }

    // Index ruler.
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
    for (int idx : ticks) {
        const float cx = bars.CenterLogical(idx);
        Color c = (idx >= rangeL && idx <= rangeR) ? Rgb(0x8EA4CD) : Rgb(0x536584);
        if (model.hasActiveStep && (idx == model.activeStep.i || idx == model.activeStep.j)) {
            c = Lighten(model.opColor, 0.1f);
        }
        DrawTextInRect(g, std::to_wstring(idx), fonts.axis, RectF(cx - 18.0f, barsBottom + 7.0f, 36.0f, 16.0f),
                       c, StringAlignmentCenter, StringAlignmentNear);
    }

    // Tick marks drawn on the device-pixel grid (crisp 1px vertical strokes).
    {
        const GraphicsState tickState = g.Save();
        g.ResetTransform();
        g.SetPageUnit(UnitPixel);
        const SmoothingMode savedSmoothing = g.GetSmoothingMode();
        g.SetSmoothingMode(SmoothingModeNone);
        SolidBrush tickBrush(Rgb(0x2E4062));
        const int tickTop = bottomPx + baselineHeight + static_cast<int>(std::lround(2.0f * scale));
        const int tickHeight = std::max(2, static_cast<int>(std::lround(3.0f * scale)));
        for (int idx : ticks) {
            const int xPx = static_cast<int>(std::lround(bars.CenterXPx(idx)));
            g.FillRectangle(&tickBrush, Rect(xPx, tickTop, 1, tickHeight));
        }
        g.SetSmoothingMode(savedSmoothing);
        g.Restore(tickState);
    }
}

}  // namespace vs::ui
