#include "ui/widgets/slider.h"

#include <algorithm>

namespace vs::ui {

using namespace Gdiplus;

float SliderWidget::HandlePosition(float t) const {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    return bounds_.X + kInset + clamped * std::max(1.0f, bounds_.Width - 2.0f * kInset);
}

void SliderWidget::Render(const UiRenderContext& ctx, float t, bool active) const {
    Graphics& g = ctx.g;
    const RectF& track = bounds_;
    const float cy = track.Y + track.Height * 0.5f;
    const float hx = HandlePosition(t);

    FillRoundedRect(g, RectF(track.X, cy - 3.0f, track.Width, 6.0f), 3.0f, Rgb(0x1A2942));
    if (hx > track.X + 2.0f) {
        LinearGradientBrush brush(PointF(track.X, 0.0f), PointF(track.GetRight(), 0.0f),
                                  Rgb(pal::Accent), Rgb(pal::Cyan));
        FillRoundedRect(g, RectF(track.X, cy - 3.0f, hx - track.X, 6.0f), 3.0f, brush);
    }

    const RectF hitArea(track.X - 12.0f, cy - 16.0f, track.Width + 24.0f, 32.0f);
    const bool hovered = active || ctx.IsHover(hitArea);
    if (hovered) FillCircle(g, hx, cy, active ? 12.5f : 11.0f, Rgb(pal::Accent, active ? 56 : 38));
    FillCircle(g, hx, cy + 1.2f, 8.2f, Color(95, 0, 0, 0));
    FillCircle(g, hx, cy, 8.2f, Color(245, 248, 255));
    FillCircle(g, hx, cy, 3.3f, Rgb(pal::Accent));
}

}  // namespace vs::ui
