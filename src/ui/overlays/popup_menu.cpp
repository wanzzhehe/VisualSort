#include "ui/overlays/popup_menu.h"

namespace vs::ui {

using namespace Gdiplus;

void PopupMenu::Render(const UiRenderContext& ctx) const {
    const PopupModel& model = ctx.model->popup;
    if (!model.visible || !model.items) return;
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const RectF& box = model.box;
    const int count = static_cast<int>(model.items->size());

    FillRoundedRect(g, RectF(box.X - 3.0f, box.Y + 6.0f, box.Width + 6.0f, box.Height + 2.0f), 14.0f,
                    Color(75, 0, 0, 0));
    FillRoundedRect(g, RectF(box.X - 1.0f, box.Y + 3.0f, box.Width + 2.0f, box.Height + 2.0f), 12.0f,
                    Color(46, 0, 0, 0));
    FillRoundedRect(g, box, 11.0f, Rgb(pal::PopupBg));
    DrawRoundedRect(g, box, 11.0f, Rgb(pal::PopupBorder), 1.2f);

    for (int i = 0; i < count; ++i) {
        const float itemY = box.Y + 4.0f + static_cast<float>(i) * 34.0f;
        const RectF item(box.X + 4.0f, itemY + 2.0f, box.Width - 8.0f, 30.0f);
        const bool hovered = (i == model.hover);
        const bool selected = (i == model.selected);
        if (hovered) {
            FillRoundedRect(g, item, 7.0f, selected ? Rgb(0x29457F) : Rgb(pal::PopupHover));
        } else if (selected) {
            FillRoundedRect(g, item, 7.0f, Rgb(0x1B2F56));
        }
        DrawTextInRect(g, (*model.items)[static_cast<std::size_t>(i)], fonts.dropdown,
                       RectF(item.X + 12.0f, item.Y, item.Width - 42.0f, item.Height),
                       selected ? Rgb(pal::AccentBright) : (hovered ? Color(245, 248, 255) : Rgb(0xD7E1F4)),
                       StringAlignmentNear, StringAlignmentCenter, true);
        if (selected) {
            Pen pen(Rgb(pal::AccentBright), 1.9f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            const float cx = item.GetRight() - 16.0f;
            const float cy = item.Y + item.Height * 0.5f;
            PointF pts[3] = {{cx - 4.2f, cy + 0.3f}, {cx - 1.2f, cy + 3.4f}, {cx + 4.6f, cy - 3.4f}};
            g.DrawLines(&pen, pts, 3);
        }
    }
}

}  // namespace vs::ui
