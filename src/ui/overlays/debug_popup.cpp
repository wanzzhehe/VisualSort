#include "ui/overlays/debug_popup.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/widgets/button.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {
constexpr float kDebugLineHeight = 17.0f;
constexpr float kDebugContentTop = 56.0f;
constexpr float kDebugBottomPad = 16.0f;
}  // namespace

DebugPopup::DebugPopup() {
    clearButton_.SetLabel(L"清空");
    closeButton_.SetLabel(L"关闭");
    AddButton(clearButton_);
    AddButton(closeButton_);
}

void DebugPopup::Update(const UiRenderContext& ctx) {
    const UiLayout& layout = *ctx.layout;
    const bool visible = ctx.model->debug.visible;
    clearButton_.SetBounds(layout.debugClear);
    clearButton_.SetVisible(visible);
    closeButton_.SetBounds(layout.debugClose);
    closeButton_.SetVisible(visible);
    UpdateButtons(ctx);
}

void DebugPopup::Render(const UiRenderContext& ctx) const {
    const DebugModel& debug = ctx.model->debug;
    if (!debug.visible || !debug.text) return;

    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const UiLayout& layout = *ctx.layout;
    const RectF& box = layout.debugPopup;

    FillRoundedRect(g, RectF(box.X - 3.0f, box.Y + 7.0f, box.Width + 6.0f, box.Height + 2.0f), 16.0f,
                    Color(90, 0, 0, 0));
    FillRoundedRect(g, RectF(box.X - 1.0f, box.Y + 3.0f, box.Width + 2.0f, box.Height + 2.0f), 14.0f,
                    Color(50, 0, 0, 0));
    FillRoundedRect(g, box, 13.0f, Rgb(0x0E1729));
    DrawRoundedRect(g, box, 13.0f, Rgb(0x3E5888), 1.2f);

    DrawTextInRect(g, L"调试输出", fonts.cardTitle,
                   RectF(box.X + 18.0f, box.Y + 11.0f, 220.0f, 30.0f), Rgb(pal::Text),
                   StringAlignmentNear, StringAlignmentCenter);

    clearButton_.Render(ctx);
    closeButton_.Render(ctx);

    const RectF content(box.X + 16.0f, box.Y + kDebugContentTop,
                        box.Width - 32.0f, box.Height - kDebugContentTop - kDebugBottomPad);
    FillRoundedRect(g, content, 9.0f, Rgb(0x091221));
    DrawRoundedRect(g, content, 9.0f, Rgb(0x1B2942), 1.0f);

    const RectF textRect(content.X + 10.0f, content.Y + 8.0f,
                         content.Width - 20.0f, content.Height - 16.0f);
    if (textRect.Width <= 0.0f || textRect.Height <= 0.0f) return;

    std::vector<std::wstring> lines;
    lines.emplace_back();
    for (wchar_t ch : *debug.text) {
        if (ch == L'\r') continue;
        if (ch == L'\n') {
            lines.emplace_back();
        } else {
            lines.back().push_back(ch);
        }
    }
    const bool empty = debug.text->empty();
    const int visibleLines = std::max(1, static_cast<int>(std::floor(textRect.Height / kDebugLineHeight)));
    const int maxScroll = std::max(0, static_cast<int>(lines.size()) - visibleLines);
    const int startLine = debug.followTail
                              ? maxScroll
                              : std::clamp(debug.scrollLines, 0, maxScroll);

    const GraphicsState saved = g.Save();
    g.SetClip(textRect, CombineModeReplace);
    if (empty) {
        DrawTextInRect(g, L"（暂无调试输出）", fonts.small,
                       RectF(textRect.X, textRect.Y, textRect.Width, kDebugLineHeight),
                       Rgb(0x667795), StringAlignmentNear, StringAlignmentCenter);
    } else {
        for (int row = 0; row < visibleLines && startLine + row < static_cast<int>(lines.size()); ++row) {
            const std::wstring& line = lines[static_cast<std::size_t>(startLine + row)];
            if (line.empty()) continue;
            DrawTextExact(g, line, fonts.apiMono, textRect.X,
                          textRect.Y + static_cast<float>(row) * kDebugLineHeight, Rgb(0xD6E1F7));
        }
    }
    g.Restore(saved);

    if (maxScroll > 0) {
        const float trackX = content.GetRight() - 7.0f;
        const float trackY = textRect.Y;
        const float trackH = textRect.Height;
        FillRoundedRect(g, RectF(trackX, trackY, 3.0f, trackH), 1.5f, Rgb(0x1B2942));
        const float thumbH = std::max(18.0f, trackH * static_cast<float>(visibleLines) /
                                                   static_cast<float>(lines.size()));
        const float maxThumbY = std::max(0.0f, trackH - thumbH);
        const float thumbY = startLine <= 0
                                 ? trackY
                                 : trackY + maxThumbY * static_cast<float>(startLine) /
                                                 static_cast<float>(maxScroll);
        FillRoundedRect(g, RectF(trackX, thumbY, 3.0f, thumbH), 1.5f, Rgb(0x5F7FB8));
    }
}

}  // namespace vs::ui
