#include "ui/widgets/window_button.h"

namespace vs::ui {

using namespace Gdiplus;

void WindowButtonWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool hover = ctx.IsHover(rect);
    const bool pressed = IsPressed(ctx);
    const bool close = (kind_ == Kind::Close);

    if (hover || pressed) {
        Color bg;
        if (close) {
            bg = pressed ? Rgb(0x9E1F14) : Rgb(0xC42B1C);
        } else {
            bg = pressed ? Color(60, 255, 255, 255) : Color(32, 255, 255, 255);
        }
        FillRoundedRect(g, RectF(rect.X + 3.0f, rect.Y + 3.0f, rect.Width - 6.0f, rect.Height - 6.0f),
                        7.0f, bg);
    }

    const Color fg = close && (hover || pressed) ? Color(250, 252, 255)
                     : (hover || pressed)   ? Rgb(0xF4F7FF)
                                            : Rgb(0xB9C6DF);
    const float cx = rect.X + rect.Width * 0.5f;
    const float cy = rect.Y + rect.Height * 0.5f;
    Pen pen(fg, 1.35f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);

    switch (kind_) {
        case Kind::Minimize:
            // Short horizontal bar, same visual width as the maximize square.
            g.DrawLine(&pen, cx - 4.6f, cy, cx + 4.6f, cy);
            break;
        case Kind::Maximize:
            if (!restore_) {
                // Rounded square outline.
                GraphicsPath box;
                BuildRoundedRectPath(box, RectF(cx - 4.6f, cy - 4.6f, 9.2f, 9.2f), 1.8f);
                g.DrawPath(&pen, &box);
            } else {
                // Two overlapping rounded squares: the front square sits at the
                // bottom-left and the back one peeks out at the top-right.
                constexpr float kSize = 7.6f;
                constexpr float kShift = 2.3f;
                constexpr float kRadius = 1.7f;
                const RectF front(cx - kSize * 0.5f - kShift * 0.5f, cy - kSize * 0.5f + kShift * 0.5f,
                                  kSize, kSize);
                const RectF back(cx - kSize * 0.5f + kShift * 0.5f, cy - kSize * 0.5f - kShift * 0.5f,
                                 kSize, kSize);
                GraphicsPath frontPath, backPath;
                BuildRoundedRectPath(frontPath, front, kRadius);
                BuildRoundedRectPath(backPath, back, kRadius);
                const GraphicsState saved = g.Save();
                g.SetClip(&frontPath, CombineModeExclude);
                g.DrawPath(&pen, &backPath);
                g.Restore(saved);
                g.DrawPath(&pen, &frontPath);
            }
            break;
        case Kind::Close:
            g.DrawLine(&pen, cx - 4.6f, cy - 4.6f, cx + 4.6f, cy + 4.6f);
            g.DrawLine(&pen, cx + 4.6f, cy - 4.6f, cx - 4.6f, cy + 4.6f);
            break;
    }
}

}  // namespace vs::ui
