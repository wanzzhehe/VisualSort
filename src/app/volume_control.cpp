#include "app/volume_control.h"

#include <algorithm>
#include <cmath>

#include "audio/audio_engine.h"
#include "ui/core/numeric_ranges.h"
#include "ui/core/ui_context.h"
#include "ui/widgets/slider.h"

namespace vs {

using namespace Gdiplus;

VolumeControl::~VolumeControl() {
    ReleaseUnderlay();
}

void VolumeControl::SetDragging(bool dragging) {
    dragging_ = dragging;
    if (dragging_) popupOpen_ = true;
}

bool VolumeControl::HitButton(float x, float y) const {
    return geometry_.button.Contains(x, y);
}

bool VolumeControl::HitPopup(float x, float y) const {
    return geometry_.popup.Contains(x, y);
}

bool VolumeControl::HitSlider(float x, float y) const {
    const RectF& track = geometry_.track;
    return x >= track.X - 8.0f && x <= track.GetRight() + 8.0f &&
           y >= track.Y - 14.0f && y <= track.GetBottom() + 14.0f;
}

bool VolumeControl::HitButtonOrPopup(float x, float y) const {
    return HitButton(x, y) || (popupOpen_ && HitPopup(x, y));
}

bool VolumeControl::UpdateHover(float x, float y, bool audioAvailable) {
    const bool wasOpen = popupOpen_;
    bool open = false;
    if (audioAvailable) {
        const bool overButton = HitButton(x, y);
        const bool overOpenArea = popupOpen_ &&
                                  x >= geometry_.popup.X && x <= geometry_.popup.GetRight() &&
                                  y >= geometry_.button.Y && y <= geometry_.popup.GetBottom();
        open = overButton || overOpenArea;
    }
    popupOpen_ = open;
    return popupOpen_ != wasOpen;
}

bool VolumeControl::CloseOnLeave() {
    const bool hadPopup = popupOpen_ && !dragging_;
    if (!dragging_) popupOpen_ = false;
    return hadPopup;
}

void VolumeControl::SetVolumeFromX(float x, AudioEngine& audio) {
    const RectF& track = geometry_.track;
    const float usable = std::max(1.0f, track.Width - 2.0f * ui::SliderWidget::kInset);
    const float t = ui::numeric::Clamp01((x - (track.X + ui::SliderWidget::kInset)) / usable);
    audio.SetVolume(std::round(t * 100.0f) / 100.0f);  // 1% steps
    popupOpen_ = true;
}

void VolumeControl::AdjustVolumeByWheel(int delta, AudioEngine& audio) {
    const float step = static_cast<float>(delta) / 120.0f * 0.05f;
    audio.SetVolume(std::round(std::clamp(audio.Volume() + step, 0.0f, 1.0f) * 100.0f) / 100.0f);
    popupOpen_ = true;
}

void VolumeControl::ReleaseUnderlay() {
    if (underlayDc_) {
        if (underlayOldBitmap_) SelectObject(underlayDc_, underlayOldBitmap_);
        if (underlayBitmap_) DeleteObject(underlayBitmap_);
        DeleteDC(underlayDc_);
    }
    underlayDc_ = nullptr;
    underlayBitmap_ = nullptr;
    underlayOldBitmap_ = nullptr;
    underlayX_ = 0;
    underlayY_ = 0;
    underlayW_ = 0;
    underlayH_ = 0;
    overlayValid_ = false;
}

void VolumeControl::InvalidateOverlay() {
    ReleaseUnderlay();
    overlayVisible_ = false;
    overlayAudioEnabled_ = true;
    overlayDragging_ = false;
    overlaySliderHover_ = false;
    overlayVolume_ = -1.0f;
}

bool VolumeControl::SaveUnderlay(Graphics& g, const ui::UiRenderContext& ctx) {
    ReleaseUnderlay();
    const float scale = std::max(0.5f, ctx.dpiScale);
    const int physW = std::max(1, static_cast<int>(std::ceil(ctx.viewWidth * scale)));
    const int physH = std::max(1, static_cast<int>(std::ceil(ctx.viewHeight * scale)));
    const RectF box = geometry_.popup;
    int x0 = static_cast<int>(std::floor((box.X - 4.0f) * scale));
    int y0 = static_cast<int>(std::floor((box.Y - 2.0f) * scale));
    int x1 = static_cast<int>(std::ceil((box.GetRight() + 4.0f) * scale));
    int y1 = static_cast<int>(std::ceil((box.GetBottom() + 10.0f) * scale));
    x0 = std::clamp(x0, 0, physW);
    y0 = std::clamp(y0, 0, physH);
    x1 = std::clamp(x1, 0, physW);
    y1 = std::clamp(y1, 0, physH);
    if (x1 <= x0 || y1 <= y0) return false;

    const int w = x1 - x0;
    const int h = y1 - y0;
    HDC target = g.GetHDC();
    if (!target) return false;
    HDC mem = CreateCompatibleDC(target);
    HBITMAP bitmap = mem ? CreateCompatibleBitmap(target, w, h) : nullptr;
    if (!mem || !bitmap) {
        if (bitmap) DeleteObject(bitmap);
        if (mem) DeleteDC(mem);
        g.ReleaseHDC(target);
        return false;
    }
    HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
    BitBlt(mem, 0, 0, w, h, target, x0, y0, SRCCOPY);
    g.ReleaseHDC(target);

    underlayDc_ = mem;
    underlayBitmap_ = bitmap;
    underlayOldBitmap_ = oldBitmap;
    underlayX_ = x0;
    underlayY_ = y0;
    underlayW_ = w;
    underlayH_ = h;
    overlayValid_ = true;
    return true;
}

void VolumeControl::RestoreUnderlay(Graphics& g) {
    if (!overlayValid_ || !underlayDc_) return;
    HDC target = g.GetHDC();
    if (target) {
        BitBlt(target, underlayX_, underlayY_, underlayW_, underlayH_, underlayDc_, 0, 0, SRCCOPY);
        g.ReleaseHDC(target);
    }
}

void VolumeControl::UpdateOverlay(Graphics& g, const ui::UiRenderContext& ctx) {
    const bool visible = ctx.model->volume.visible;
    if (!visible) {
        if (overlayVisible_) {
            RestoreUnderlay(g);
            overlayVisible_ = false;
        }
        return;
    }

    const bool enabled = ctx.model->header.audioEnabled;
    const bool dragging = ctx.model->volume.dragging;
    const float volume = ctx.model->volume.volume;
    const RectF& track = ctx.layout->volumeTrack;
    const float cy = track.Y + track.Height * 0.5f;
    const RectF hitArea(track.X - 12.0f, cy - 16.0f, track.Width + 24.0f, 32.0f);
    const bool sliderHover = ctx.IsHover(hitArea);
    if (overlayVisible_ && overlayAudioEnabled_ == enabled && overlayDragging_ == dragging &&
        overlaySliderHover_ == sliderHover && overlayVolume_ == volume) {
        return;
    }

    if (!overlayValid_) SaveUnderlay(g, ctx);
    if (overlayValid_) RestoreUnderlay(g);
    popupWidget_.Render(ctx);
    overlayVisible_ = true;
    overlayAudioEnabled_ = enabled;
    overlayDragging_ = dragging;
    overlaySliderHover_ = sliderHover;
    overlayVolume_ = volume;
}

}  // namespace vs
