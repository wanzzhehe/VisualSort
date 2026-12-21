#include "ui/widgets/chip.h"

namespace vs::ui {

using namespace Gdiplus;

void ChipWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool hover = ctx.IsHover(rect);
    const bool tab = (style_ == Style::Tab);
    const float radius = tab ? 10.0f : 6.0f;
    const Font& font = tab ? ctx.fonts.tab : ctx.fonts.smallBold;

    if (selected_) {
        FillRoundedRect(g, rect, radius, Rgb(0x30498B));
        DrawRoundedRect(g, rect, radius, Rgb(0x5E80E2, 220), tab ? 1.2f : 1.0f);
    } else if (tab) {
        FillRoundedRect(g, rect, radius, hover ? Rgb(0x182744) : Rgb(0x101A2E));
        DrawRoundedRect(g, rect, radius, hover ? Rgb(0x344970) : Rgb(0x243350), 1.0f);
    } else {
        FillRoundedRect(g, rect, radius,
                        IsPressed(ctx) ? Rgb(0x14203A) : (hover ? Rgb(0x182744) : Rgb(0x0F1A2E)));
        DrawRoundedRect(g, rect, radius, hover ? Rgb(0x344970) : Rgb(0x22314D), 1.0f);
    }

    const Color fg = selected_ ? Color(248, 250, 255) : (hover ? Rgb(0xD9E3F7) : Rgb(0x8FA0BF));
    DrawTextCentered(g, label_, font, rect.X + rect.Width * 0.5f, rect.Y + rect.Height * 0.5f, fg);
}

void SwitchChipWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool on = on_;
    const bool hover = ctx.IsHover(rect);
    const Color bg = on ? (hover ? Rgb(0x163447) : Rgb(0x112B3B))
                        : (IsPressed(ctx) ? Rgb(0x0D1526) : (hover ? Rgb(0x182744) : Rgb(0x101A2E)));
    const Color border = on ? Rgb(pal::Cyan, hover ? 190 : 130)
                            : (hover ? Rgb(0x344970) : Rgb(0x243350));
    const Color fg = on ? Rgb(0xC4EEFF) : (hover ? Rgb(0xD9E3F7) : Rgb(0x8FA0BF));
    FillRoundedRect(g, rect, 10.0f, bg);
    DrawRoundedRect(g, rect, 10.0f, border, 1.0f);
    DrawTextInRect(g, label_, ctx.fonts.tinyBold, RectF(rect.X + 7.0f, rect.Y, rect.Width - 37.0f, rect.Height), fg,
                   StringAlignmentNear, StringAlignmentCenter, true);
    const RectF track(rect.GetRight() - 6.0f - 22.0f, rect.Y + (rect.Height - 12.0f) * 0.5f, 22.0f, 12.0f);
    FillRoundedRect(g, track, 6.0f, on ? Rgb(pal::Cyan, 150) : Rgb(0x22314D));
    FillCircle(g, on ? track.GetRight() - 5.5f : track.X + 5.5f, track.Y + 6.0f, 3.8f,
               on ? Rgb(0xEAFBFF) : Rgb(0x8FA0BF));
}

void SoundToggleWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    // The pill stays highlighted while its volume popover is open.
    const bool hover = ctx.IsHover(rect) || ctx.model->volume.visible;
    Color bg = Rgb(0x121C31);
    Color border = Rgb(0x273654);
    Color fg = Rgb(0x97A8C7);
    if (!enabled_) {
        bg = Rgb(0x10192B);
        border = Rgb(0x1F2C44);
        fg = Rgb(pal::TextFaint);
    } else if (on_) {
        bg = hover ? Color(255, 22, 47, 64) : Color(255, 17, 40, 55);
        border = Rgb(pal::Cyan, hover ? 160 : 110);
        fg = Rgb(0xC4EEFF);
    } else if (hover) {
        bg = Rgb(0x19253D);
        border = Rgb(0x364A70);
        fg = Rgb(0xB6C4DD);
    }
    FillRoundedRect(g, rect, 10.0f, bg);
    DrawRoundedRect(g, rect, 10.0f, border, 1.0f);

    const Icon icon = enabled_ && on_ ? Icon::SpeakerOn : Icon::SpeakerOff;
    const std::wstring& soundLabel = !enabled_ ? L"无音频设备" : (on_ ? L"音效：开" : L"音效：关");
    const float labelW = MeasureTextWidth(g, soundLabel, ctx.fonts.smallBold);
    const float contentW = 16.0f + 7.0f + labelW;
    const float contentLeft = rect.X + (rect.Width - contentW) * 0.5f;
    const float cy = rect.Y + rect.Height * 0.5f;
    DrawIcon(g, icon, contentLeft + 8.0f, cy, fg, false);
    DrawTextCentered(g, soundLabel, ctx.fonts.smallBold, contentLeft + 23.0f + labelW * 0.5f, cy, fg);
}

}  // namespace vs::ui
