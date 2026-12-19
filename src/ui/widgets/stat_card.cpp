#include "ui/widgets/stat_card.h"

#include "ui/widgets/icon.h"

namespace vs::ui {

using namespace Gdiplus;

void StatCardWidget::Configure(int iconIndex, const wchar_t* label, long long value) {
    iconIndex_ = iconIndex;
    label_ = label;
    value_ = value;
}

void StatCardWidget::RenderContent(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const RectF& r = bounds_;
    static const unsigned kColors[4] = {pal::Amber, pal::Cyan, pal::Violet, pal::Green};
    const Color accent = Rgb(kColors[std::clamp(iconIndex_, 0, 3)]);

    const RectF tile(r.X + 14.0f, r.Y + (r.Height - 40.0f) * 0.5f, 40.0f, 40.0f);
    FillRoundedRect(g, tile, 12.0f, WithAlpha(accent, 30));
    DrawRoundedRect(g, tile, 12.0f, WithAlpha(accent, 55), 1.0f);
    DrawStatIcon(g, iconIndex_, tile.X + tile.Width * 0.5f, tile.Y + tile.Height * 0.5f, accent);

    const float textX = r.X + 66.0f;
    DrawTextInRect(g, label_, ctx.fonts.statLabel, RectF(textX, r.Y + 13.0f, r.Width - 74.0f, 18.0f),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter, true);
    DrawTextInRect(g, FormatCount(value_), ctx.fonts.statValue,
                   RectF(textX, r.Y + 31.0f, r.Width - 72.0f, 42.0f), Rgb(pal::Text),
                   StringAlignmentNear, StringAlignmentCenter, true);
}

}  // namespace vs::ui
