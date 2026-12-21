#include "ui/widgets/button.h"

namespace vs::ui {

using namespace Gdiplus;

ButtonWidget* UiComponent::HitButton(float x, float y) const {
    for (ButtonWidget* button : buttons_) {
        if (button->HitTest(x, y)) return button;
    }
    return nullptr;
}

void UiComponent::UpdateButtons(const UiRenderContext& ctx) {
    for (ButtonWidget* button : buttons_) button->TrackHover(ctx);
}

bool ButtonWidget::Press() {
    if (!enabled_ || !visible_) return false;
    pressed_ = true;
    if (onPress_) onPress_();
    return true;
}

void ButtonWidget::Release(bool inside) {
    if (!pressed_) return;
    pressed_ = false;
    if (onRelease_) onRelease_();
    if (inside) Click();
}

void ButtonWidget::TrackHover(const UiRenderContext& ctx) {
    SetHovered(visible_ && ctx.IsHover(bounds_));
}

void ButtonWidget::SetHovered(bool hovered) {
    if (hovered_ == hovered) return;
    hovered_ = hovered;
    if (onHover_) onHover_(hovered);
}

void ButtonWidget::Click() const {
    if (!enabled_ || !visible_ || !onClick_) return;
    onClick_();
}

void ButtonWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool hover = ctx.IsHover(rect);
    const bool pressed = IsPressed(ctx);
    const Font& font = (primary_ || rect.Height >= 36.0f) ? ctx.fonts.button : ctx.fonts.buttonSmall;
    const float textW = MeasureTextWidth(g, label_, font);
    const bool hasIcon = icon_ != Icon::None;
    const float iconSlot = hasIcon ? 16.0f : 0.0f;
    const float iconGap = hasIcon ? 7.0f : 0.0f;
    const float contentW = iconSlot + iconGap + textW;
    const float startX = rect.X + (rect.Width - contentW) * 0.5f;
    const float cy = rect.Y + rect.Height * 0.5f;
    const float iconCx = startX + iconSlot * 0.5f;
    const float textCx = startX + iconSlot + iconGap + textW * 0.5f;

    if (!enabled_) {
        FillRoundedRect(g, rect, 11.0f, Rgb(0x111A2C));
        DrawRoundedRect(g, rect, 11.0f, Rgb(0x1D2940), 1.0f);
        if (hasIcon) DrawIcon(g, icon_, iconCx, cy, Rgb(0x4C5C79), primary_);
        DrawTextCentered(g, label_, font, textCx, cy, Rgb(0x4C5C79));
        return;
    }

    if (primary_) {
        const Color cTop = hover ? Rgb(0x7C9AFF) : Rgb(0x6B8AFD);
        const Color cBottom = pressed ? Rgb(0x3353DB) : (hover ? Rgb(0x5475FF) : Rgb(0x4466F5));
        FillRoundedRect(g, RectF(rect.X + 4.0f, rect.Y + 4.0f, rect.Width - 8.0f, rect.Height), 12.0f,
                        Rgb(pal::AccentDeep, 56));
        LinearGradientBrush brush(PointF(rect.X, rect.Y), PointF(rect.X, rect.GetBottom()), cTop, cBottom);
        FillRoundedRect(g, rect, 11.0f, brush);
        DrawRoundedRect(g, rect, 11.0f, Color(80, 255, 255, 255), 1.0f);
        if (hasIcon) DrawIcon(g, icon_, iconCx, cy, Color(246, 250, 255), true);
        DrawTextCentered(g, label_, font, textCx, cy, Color(250, 252, 255));
    } else {
        const Color bg = pressed ? Rgb(pal::BtnSecondaryPressed)
                                 : (hover ? Rgb(pal::BtnSecondaryHover) : Rgb(pal::BtnSecondary));
        const Color border = hover ? Rgb(pal::BtnSecondaryBorderHover) : Rgb(pal::BtnSecondaryBorder);
        const Color fg = hover ? Rgb(0xEDF3FF) : Rgb(0xCCD8EF);
        FillRoundedRect(g, rect, 11.0f, bg);
        DrawRoundedRect(g, rect, 11.0f, border, 1.0f);
        if (hasIcon) DrawIcon(g, icon_, iconCx, cy, fg, false);
        DrawTextCentered(g, label_, font, textCx, cy, fg);
    }
}

}  // namespace vs::ui
