#include "ui/panels/header_panel.h"

#include "ui/widgets/icon.h"

namespace vs::ui {

using namespace Gdiplus;

HeaderPanel::HeaderPanel() {
    AddButton(soundToggle_);
    AddButton(minimizeButton_);
    AddButton(maximizeButton_);
    AddButton(closeButton_);
}

void HeaderPanel::Update(const UiRenderContext& ctx) {
    const HeaderModel& header = ctx.model->header;
    const UiLayout& layout = *ctx.layout;
    soundToggle_.SetBounds(layout.btnSound);
    soundToggle_.SetEnabled(header.audioAvailable);
    soundToggle_.SetOn(header.audioEnabled);
    minimizeButton_.SetBounds(layout.btnWinMin);
    maximizeButton_.SetBounds(layout.btnWinMax);
    maximizeButton_.SetRestoreGlyph(header.windowMaximized);
    closeButton_.SetBounds(layout.btnWinClose);
    UpdateButtons(ctx);
}

void HeaderPanel::Render(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const UiLayout& layout = *ctx.layout;
    const float cy = 32.0f;

    // Logo tile.
    const RectF logo(10.0f, 13.0f, 38.0f, 38.0f);
    LinearGradientBrush logoBrush(PointF(logo.X, logo.Y), PointF(logo.GetRight(), logo.GetBottom()),
                                  Rgb(0x7B98FF), Rgb(0x3D5BF0));
    FillRoundedRect(g, logo, 11.0f, logoBrush);
    DrawRoundedRect(g, logo, 11.0f, Color(55, 255, 255, 255), 1.0f);
    const float barsX = logo.X + 9.0f;
    const float barsBottom = logo.Y + 29.0f;
    const float heights[4] = {9.0f, 15.0f, 21.0f, 13.0f};
    for (int i = 0; i < 4; ++i) {
        FillRoundedRect(g, RectF(barsX + i * 5.4f, barsBottom - heights[i], 3.8f, heights[i]), 1.6f,
                        Color(238, 255, 255, 255));
    }

    DrawTextInRect(g, L"VisualSort", fonts.brandTitle, RectF(58.0f, 8.0f, 240.0f, 30.0f),
                   Rgb(pal::Text), StringAlignmentNear, StringAlignmentCenter);
    DrawTextInRect(g, L"排序算法可视化实验室", fonts.brandSub, RectF(59.0f, 36.0f, 300.0f, 18.0f),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);

    // QuickJS status badge.
    const RectF& badge = layout.quickJsBadge;
    FillRoundedRect(g, badge, 10.0f, Color(215, 17, 29, 51));
    DrawRoundedRect(g, badge, 10.0f, Rgb(0x213252), 1.0f);
    FillCircle(g, badge.X + 16.0f, cy, 3.2f, Rgb(pal::Green));
    FillCircle(g, badge.X + 16.0f, cy, 6.2f, Rgb(pal::Green, 36));
    DrawTextInRect(g, L"QuickJS 引擎已就绪", fonts.small,
                   RectF(badge.X + 27.0f, badge.Y, badge.Width - 32.0f, badge.Height),
                   Rgb(0xB6C7E4), StringAlignmentNear, StringAlignmentCenter, true);

    // Sound toggle pill and the caption buttons on the same row.
    soundToggle_.Render(ctx);
    minimizeButton_.Render(ctx);
    maximizeButton_.Render(ctx);
    closeButton_.Render(ctx);

    DrawLine(g, 10.0f, 63.5f, ctx.viewWidth - 10.0f, 63.5f, Rgb(pal::HeaderLine), 1.0f);
}

}  // namespace vs::ui
