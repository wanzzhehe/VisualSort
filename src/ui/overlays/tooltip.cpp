#include "ui/overlays/tooltip.h"

#include <algorithm>

namespace vs::ui {

using namespace Gdiplus;

void Tooltip::Render(const UiRenderContext& ctx) const {
    const TooltipModel& model = ctx.model->tooltip;
    if (!model.visible || !ctx.mouseInside) return;

    Graphics& g = ctx.g;
    const float tw = MeasureTextWidth(g, model.text, ctx.fonts.tooltip);
    const float w = tw + 22.0f;
    const float h = 28.0f;
    float x = ctx.mouseX + 14.0f;
    float y = ctx.mouseY - 36.0f;
    if (x + w > ctx.viewWidth - 8.0f) x = ctx.mouseX - w - 12.0f;
    if (y < 8.0f) y = ctx.mouseY + 20.0f;
    x = std::clamp(x, 8.0f, std::max(8.0f, ctx.viewWidth - w - 8.0f));
    y = std::clamp(y, 8.0f, std::max(8.0f, ctx.viewHeight - h - 8.0f));

    const RectF box(x, y, w, h);
    FillRoundedRect(g, RectF(box.X, box.Y + 2.0f, box.Width, box.Height), 9.0f, Color(60, 0, 0, 0));
    FillRoundedRect(g, box, 8.0f, Rgb(0x1C2D4B));
    DrawRoundedRect(g, box, 8.0f, Rgb(0x3D5A94), 1.0f);
    DrawTextInRect(g, model.text, ctx.fonts.tooltip, RectF(box.X + 11.0f, box.Y, tw + 6.0f, h),
                   Color(236, 242, 255), StringAlignmentNear, StringAlignmentCenter);
}

}  // namespace vs::ui
