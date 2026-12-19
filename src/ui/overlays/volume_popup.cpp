#include "ui/overlays/volume_popup.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/widgets/icon.h"
#include "ui/widgets/slider.h"

namespace vs::ui {

using namespace Gdiplus;

void VolumePopup::Render(const UiRenderContext& ctx) const {
    const VolumeModel& volume = ctx.model->volume;
    if (!volume.visible || !ctx.model->header.audioAvailable) return;

    Graphics& g = ctx.g;
    const UiLayout& layout = *ctx.layout;
    const RectF& box = layout.volumePopup;

    // Soft shadow + popover body.
    FillRoundedRect(g, RectF(box.X - 2.0f, box.Y + 6.0f, box.Width + 4.0f, box.Height + 2.0f), 14.0f,
                    Color(75, 0, 0, 0));
    FillRoundedRect(g, RectF(box.X - 1.0f, box.Y + 3.0f, box.Width + 2.0f, box.Height + 2.0f), 12.0f,
                    Color(42, 0, 0, 0));
    FillRoundedRect(g, box, 11.0f, Rgb(0x111C31));
    DrawRoundedRect(g, box, 11.0f, Rgb(0x3A5079), 1.2f);

    const float cy = layout.volumeTrack.Y + layout.volumeTrack.Height * 0.5f;
    const bool enabled = ctx.model->header.audioEnabled;
    const Color iconColor = enabled ? Rgb(0xC4EEFF) : Rgb(0x7E90AF);
    DrawIcon(g, enabled ? Icon::SpeakerOn : Icon::SpeakerOff, box.X + 20.0f, cy, iconColor, false);

    SliderWidget slider;
    slider.SetBounds(layout.volumeTrack);
    slider.Render(ctx, volume.volume, volume.dragging);

    const int percent = static_cast<int>(std::lround(std::clamp(volume.volume, 0.0f, 1.0f) * 100.0f));
    const std::wstring text = std::to_wstring(percent) + L"%";
    const float textW = MeasureTextWidth(g, text, ctx.fonts.smallBold);
    DrawTextCentered(g, text, ctx.fonts.smallBold, box.GetRight() - 12.0f - textW * 0.5f, cy, Rgb(0xD9E3F6));
}

}  // namespace vs::ui
