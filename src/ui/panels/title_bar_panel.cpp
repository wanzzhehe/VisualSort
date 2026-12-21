#include "ui/panels/title_bar_panel.h"

#include <algorithm>

namespace vs::ui {

using namespace Gdiplus;

TitleBarPanel::TitleBarPanel() {
    AddButton(minimizeButton_);
    AddButton(maximizeButton_);
    AddButton(closeButton_);
}

void TitleBarPanel::Update(const UiRenderContext& ctx) {
    const UiLayout& layout = *ctx.layout;
    const HeaderModel& header = ctx.model->header;
    minimizeButton_.SetBounds(layout.btnWinMin);
    maximizeButton_.SetBounds(layout.btnWinMax);
    maximizeButton_.SetRestoreGlyph(header.windowMaximized);
    closeButton_.SetBounds(layout.btnWinClose);
    UpdateButtons(ctx);
}

void TitleBarPanel::Render(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const float h = kTitleBarHeight;
    const float w = ctx.viewWidth;

    // Subtle dark strip over the cached background plus a bottom divider.
    SolidBrush strip(Color(120, 6, 10, 21));
    g.FillRectangle(&strip, RectF(0.0f, 0.0f, w, h));
    DrawLine(g, 0.0f, h - 0.5f, w, h - 0.5f, Rgb(pal::HeaderLine), 1.0f);

    // Mini app logo tile.
    const RectF logo(12.0f, 7.0f, 20.0f, 20.0f);
    LinearGradientBrush logoBrush(PointF(logo.X, logo.Y), PointF(logo.GetRight(), logo.GetBottom()),
                                  Rgb(0x7B98FF), Rgb(0x3D5BF0));
    FillRoundedRect(g, logo, 6.0f, logoBrush);
    DrawRoundedRect(g, logo, 6.0f, Color(55, 255, 255, 255), 1.0f);
    const float barsX = logo.X + 4.5f;
    const float barsBottom = logo.Y + 15.0f;
    const float heights[3] = {5.5f, 8.5f, 11.0f};
    for (int i = 0; i < 3; ++i) {
        FillRoundedRect(g, RectF(barsX + static_cast<float>(i) * 4.0f, barsBottom - heights[i], 2.6f, heights[i]),
                        1.1f, Color(238, 255, 255, 255));
    }

    DrawTextInRect(g, L"VisualSort — 排序算法可视化", ctx.fonts.smallBold,
                   RectF(42.0f, 0.0f, std::max(0.0f, w - 190.0f), h), Rgb(0xC9D6EE),
                   StringAlignmentNear, StringAlignmentCenter, true);

    minimizeButton_.Render(ctx);
    maximizeButton_.Render(ctx);
    closeButton_.Render(ctx);
}

}  // namespace vs::ui
