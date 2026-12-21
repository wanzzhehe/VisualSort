#include "ui/widgets/dropdown.h"

namespace vs::ui {

using namespace Gdiplus;

void DropdownWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool hover = open_ || ctx.IsHover(rect);
    const Color bg = open_ ? Rgb(0x13223D) : (hover ? Rgb(0x14223B) : Rgb(pal::Field));
    const Color border = (open_ || hover) ? Rgb(pal::Accent, 225) : Rgb(pal::FieldBorder);
    FillRoundedRect(g, rect, 10.0f, bg);
    DrawRoundedRect(g, rect, 10.0f, border, (open_ || hover) ? 1.3f : 1.0f);

    DrawTextInRect(g, label_, ctx.fonts.dropdown, RectF(rect.X + 13.0f, rect.Y, rect.Width - 42.0f, rect.Height),
                   Rgb(0xE2EAFA), StringAlignmentNear, StringAlignmentCenter, true);

    const float cx = rect.GetRight() - 18.0f;
    const float cy = rect.Y + rect.Height * 0.5f;
    Pen pen(open_ || hover ? Rgb(pal::AccentBright) : Rgb(0x8FA2C4), 1.8f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    if (open_) {
        g.DrawLine(&pen, cx - 4.2f, cy + 2.0f, cx, cy - 2.2f);
        g.DrawLine(&pen, cx + 4.2f, cy + 2.0f, cx, cy - 2.2f);
    } else {
        g.DrawLine(&pen, cx - 4.2f, cy - 2.0f, cx, cy + 2.2f);
        g.DrawLine(&pen, cx + 4.2f, cy - 2.0f, cx, cy + 2.2f);
    }
}

}  // namespace vs::ui
