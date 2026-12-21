#pragma once

#include <chrono>
#include <deque>

#include "ui/core/panel.h"
#include "ui/widgets/chip.h"

namespace vs::ui {

// Bar-chart panel: renders array members, range backdrop, highlights, values,
// grid, index ruler, legend, the current-operation strip and the bar corner
// style toggle (rounded / square).
class ChartPanel : public Panel {
public:
    ChartPanel();
    ~ChartPanel() override;
    ChartPanel(const ChartPanel&) = delete;
    ChartPanel& operator=(const ChartPanel&) = delete;

    ChipWidget& RoundedCornerButton() { return roundedCornerButton_; }
    ChipWidget& SquareCornerButton() { return squareCornerButton_; }

    // Refreshes the corner-style toggle from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

    // True while header metadata chips are animating towards their target
    // widths; the app frame loop keeps scheduling frames until it settles.
    bool ChipAnimating() const { return chipAnimating_; }

protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    ChipWidget roundedCornerButton_{ChipWidget::Style::Segment};
    ChipWidget squareCornerButton_{ChipWidget::Style::Segment};

    struct CornerSprite {
        HDC dc = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ oldBitmap = nullptr;
        int width = 0;
        int height = 0;
        unsigned bodyArgb = 0;
        bool hasBand = false;
    };

    void ReleaseSprites() const;
    const CornerSprite* EnsureSprite(int barWidth, int radius, int band, const Gdiplus::Color& body,
                                     const Gdiplus::Color& cap, bool hasBand) const;

    // deque keeps element addresses stable when new colour sprites are appended.
    mutable std::deque<CornerSprite> sprites_;
    mutable int spriteBarWidth_ = 0;
    mutable int spriteRadius_ = 0;
    mutable int spriteBand_ = 0;

    // Last drawn header chip rectangles, used for stable hover hit-testing when
    // the metadata chips collapse to dots or expand on hover. stickyChipHit_
    // covers both the previously expanded chip and its trigger dot region so
    // layout reflow can never drop the hover under a stationary pointer.
    mutable Gdiplus::RectF lastChipRects_[5];
    mutable bool chipRectsValid_ = false;
    mutable int stickyChip_ = -1;
    mutable Gdiplus::RectF stickyChipHit_;
    mutable float lastChipCardW_ = -1.0f;
    mutable float lastChipCardH_ = -1.0f;

    // Adaptive chip widths animated smoothly between collapsed/dot, partial
    // text and fully expanded states.
    mutable float animatedChipWidths_[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    mutable bool chipAnimInitialized_ = false;
    mutable bool chipAnimating_ = false;
    mutable std::chrono::steady_clock::time_point lastChipRenderTime_{};
};

}  // namespace vs::ui
