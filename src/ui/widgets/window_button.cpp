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
    Pen pen(fg, 1.4f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);

    switch (kind_) {
        case Kind::Minimize:
            g.DrawLine(&pen, cx - 5.0f, cy, cx + 5.0f, cy);
            break;
        case Kind::Maximize:
            if (!restore_) {
                g.DrawRectangle(&pen, RectF(cx - 4.5f, cy - 4.5f, 9.0f, 9.0f));
            } else {
                // Two overlapping windows: the back one peeks out at the top-right.
                g.DrawRectangle(&pen, RectF(cx - 2.5f, cy - 5.0f, 7.0f, 7.0f));
                g.DrawRectangle(&pen, RectF(cx - 4.5f, cy - 2.0f, 7.0f, 7.0f));
            }
            break;
        case Kind::Close:
            g.DrawLine(&pen, cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f);
            g.DrawLine(&pen, cx + 4.5f, cy - 4.5f, cx - 4.5f, cy + 4.5f);
            break;
    }
}

}  // namespace vs::ui
