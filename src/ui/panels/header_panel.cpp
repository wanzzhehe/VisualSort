#include "ui/panels/header_panel.h"

#include "ui/widgets/icon.h"

namespace vs::ui {

using namespace Gdiplus;

void HeaderPanel::Render(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const UiLayout& layout = *ctx.layout;
    const HeaderModel& header = ctx.model->header;
    const float cy = 32.0f;

    // Logo tile.
    const RectF logo(18.0f, 13.0f, 38.0f, 38.0f);
    LinearGradientBrush logoBrush(PointF(logo.X, logo.Y), PointF(logo.GetRight(), logo.GetBottom()),
                                  Rgb(0x7B98FF), Rgb(0x3D5BF0));
    FillRoundedRect(g, logo, 11.0f, logoBrush);
    DrawRoundedRect(g, logo, 11.0f, Color(55, 255, 255, 255), 1.0f);
    const float barsX = logo.X + 9.0f;
    const float barsBottom = logo.Y + 29.0f;
    const float heights[4] = {9.0f, 15.0f, 21.0f, 13.0f};
    for (int i = 0; i < 4; ++i) {
        FillRoundedRect(g, RectF(barsX + i * 5.4f, barsBottom - heights[i], 3.8f, heights[i]), 1.6f,
                        Color(238, 255, 255, 255));
    }

    DrawTextInRect(g, L"VisualSort", fonts.brandTitle, RectF(66.0f, 8.0f, 240.0f, 30.0f),
                   Rgb(pal::Text), StringAlignmentNear, StringAlignmentCenter);
    DrawTextInRect(g, L"排序算法可视化实验室", fonts.brandSub, RectF(67.0f, 36.0f, 300.0f, 18.0f),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);

    // QuickJS status badge.
    const RectF& badge = layout.quickJsBadge;
    FillRoundedRect(g, badge, 10.0f, Color(215, 17, 29, 51));
    DrawRoundedRect(g, badge, 10.0f, Rgb(0x213252), 1.0f);
    FillCircle(g, badge.X + 16.0f, cy, 3.2f, Rgb(pal::Green));
    FillCircle(g, badge.X + 16.0f, cy, 6.2f, Rgb(pal::Green, 36));
    DrawTextInRect(g, L"QuickJS 引擎已就绪", fonts.small,
                   RectF(badge.X + 27.0f, badge.Y, badge.Width - 32.0f, badge.Height),
                   Rgb(0xB6C7E4), StringAlignmentNear, StringAlignmentCenter, true);

    // Sound toggle pill.
    const RectF& sound = layout.btnSound;
    const bool hover = ctx.IsHover(sound) || ctx.model->volume.visible;
    Color bg = Rgb(0x121C31);
    Color border = Rgb(0x273654);
    Color fg = Rgb(0x97A8C7);
    if (!header.audioAvailable) {
        bg = Rgb(0x10192B);
        border = Rgb(0x1F2C44);
        fg = Rgb(pal::TextFaint);
    } else if (header.audioEnabled) {
        bg = hover ? Color(255, 22, 47, 64) : Color(255, 17, 40, 55);
        border = Rgb(pal::Cyan, hover ? 160 : 110);
        fg = Rgb(0xC4EEFF);
    } else if (hover) {
        bg = Rgb(0x19253D);
        border = Rgb(0x364A70);
        fg = Rgb(0xB6C4DD);
    }
    FillRoundedRect(g, sound, 10.0f, bg);
    DrawRoundedRect(g, sound, 10.0f, border, 1.0f);
    const Icon icon = header.audioAvailable && header.audioEnabled ? Icon::SpeakerOn : Icon::SpeakerOff;
    const std::wstring soundLabel = !header.audioAvailable ? L"无音频设备"
                                    : header.audioEnabled ? L"音效：开"
                                                          : L"音效：关";
    const float labelW = MeasureTextWidth(g, soundLabel, fonts.smallBold);
    const float contentW = 16.0f + 7.0f + labelW;
    const float contentLeft = sound.X + (sound.Width - contentW) * 0.5f;
    DrawIcon(g, icon, contentLeft + 8.0f, cy, fg, false);
    DrawTextCentered(g, soundLabel, fonts.smallBold, contentLeft + 23.0f + labelW * 0.5f, cy, fg);

    DrawLine(g, 18.0f, 63.5f, ctx.viewWidth - 18.0f, 63.5f, Rgb(pal::HeaderLine), 1.0f);
}

}  // namespace vs::ui
