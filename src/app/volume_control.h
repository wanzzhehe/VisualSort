#pragma once

#include <windows.h>

#include "ui/core/gdi_utils.h"
#include "ui/overlays/volume_popup.h"

namespace vs {

class AudioEngine;
namespace ui {
struct UiRenderContext;
}

// Composed controller for the sound toggle's volume popover.
//
// Owns the popup/drag state, its layout geometry and the small retained
// backbuffer underlay used to composite/restore the popover without forcing a
// full-window redraw during playback.
class VolumeControl {
public:
    struct Geometry {
        Gdiplus::RectF button;
        Gdiplus::RectF popup;
        Gdiplus::RectF track;
    };

    VolumeControl() = default;
    ~VolumeControl();

    VolumeControl(const VolumeControl&) = delete;
    VolumeControl& operator=(const VolumeControl&) = delete;

    void SetGeometry(const Geometry& geometry) { geometry_ = geometry; }
    const Geometry& GetGeometry() const { return geometry_; }

    bool PopupOpen() const { return popupOpen_; }
    bool Dragging() const { return dragging_; }
    void SetPopupOpen(bool open) { popupOpen_ = open; }
    void SetDragging(bool dragging);

    bool HitButton(float x, float y) const;
    bool HitPopup(float x, float y) const;
    bool HitSlider(float x, float y) const;
    bool HitButtonOrPopup(float x, float y) const;

    // Updates popover visibility from pointer position. Returns true when the
    // open/closed state changed.
    bool UpdateHover(float x, float y, bool audioAvailable);
    // Handles the pointer leaving the window; returns true if a visible popup
    // was closed (dragging keeps the popover open).
    bool CloseOnLeave();

    void SetVolumeFromX(float x, AudioEngine& audio);
    void AdjustVolumeByWheel(int delta, AudioEngine& audio);

    // Retained-backbuffer overlay update control.
    bool OverlayOnlyRedrawPending() const { return overlayOnlyRedraw_; }
    void RequestOverlayOnlyRedraw() { overlayOnlyRedraw_ = true; }
    void ClearOverlayOnlyRedraw() { overlayOnlyRedraw_ = false; }

    void InvalidateOverlay();
    void UpdateOverlay(Gdiplus::Graphics& g, const ui::UiRenderContext& ctx);

private:
    void ReleaseUnderlay();
    bool SaveUnderlay(Gdiplus::Graphics& g, const ui::UiRenderContext& ctx);
    void RestoreUnderlay(Gdiplus::Graphics& g);

    Geometry geometry_{};
    bool popupOpen_ = false;
    bool dragging_ = false;

    bool overlayOnlyRedraw_ = false;
    bool overlayVisible_ = false;
    bool overlayValid_ = false;
    bool overlayAudioEnabled_ = true;
    bool overlayDragging_ = false;
    bool overlaySliderHover_ = false;
    float overlayVolume_ = -1.0f;

    HDC underlayDc_ = nullptr;
    HBITMAP underlayBitmap_ = nullptr;
    HGDIOBJ underlayOldBitmap_ = nullptr;
    int underlayX_ = 0;
    int underlayY_ = 0;
    int underlayW_ = 0;
    int underlayH_ = 0;

    ui::VolumePopup popupWidget_;
};

}  // namespace vs
