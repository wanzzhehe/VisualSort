#include "ui/widgets/num_field.h"

#include <algorithm>
#include <string>

namespace vs::ui {

using namespace Gdiplus;

void NumFieldWidget::Render(const UiRenderContext& ctx, const std::wstring& text, bool editing,
                            const std::wstring& editBuffer, bool selectAll) const {
    Graphics& g = ctx.g;
    const RectF& r = bounds_;
    const bool hover = ctx.IsHover(r);
    const Color bg = editing ? Rgb(0x15243F) : (hover ? Rgb(0x101D34) : Rgb(pal::Field));
    const Color border = editing ? Rgb(pal::Accent, 245) : (hover ? Rgb(0x3D5688) : Rgb(pal::FieldBorder));
    FillRoundedRect(g, r, 9.0f, bg);
    DrawRoundedRect(g, r, 9.0f, border, editing ? 1.6f : 1.0f);

    const Font& inputFont = ctx.fonts.input;
    if (editing) {
        if (selectAll) {
            FillRoundedRect(g, RectF(r.X + 4.0f, r.Y + 4.0f, r.Width - 8.0f, r.Height - 8.0f), 6.0f,
                            Rgb(pal::Accent, 86));
        }
        if (!editBuffer.empty()) {
            DrawTextInRect(g, editBuffer, inputFont, r, Color(255, 255, 255), StringAlignmentCenter,
                           StringAlignmentCenter);
        }
        if (!selectAll) {
            // Measure with the same tight typographic box used by DrawTextInRect
            // so the caret shares the text's vertical span and baseline center.
            const std::wstring sample = editBuffer.empty() ? L"0" : editBuffer;
            const SizeF textSize = MeasureText(g, sample, inputFont);
            const float tw = editBuffer.empty() ? 0.0f : textSize.Width;
            const float cx = r.X + r.Width * 0.5f + tw * 0.5f + 2.0f;
            const float textTop = r.Y + (r.Height - textSize.Height) * 0.5f;
            const float caretTop = textTop + 1.0f;
            const float caretBottom = textTop + textSize.Height - 1.0f;
            DrawLine(g, cx, caretTop, cx, std::max(caretTop + 1.0f, caretBottom), Rgb(0xDCE8FF), 1.6f);
        }
    } else {
        DrawTextInRect(g, text, inputFont, r, Rgb(0xE7EEFB), StringAlignmentCenter, StringAlignmentCenter);
    }
}

}  // namespace vs::ui
