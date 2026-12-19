#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Full-window background: vertical gradient plus soft radial accent glows.
// Rasterising it is expensive, so it is cached in an off-screen GDI bitmap
// (rebuilt only when the window size / DPI changes) and copied with BitBlt.
class BackgroundPanel : public UiComponent {
public:
    BackgroundPanel() = default;
    ~BackgroundPanel() override;
    BackgroundPanel(const BackgroundPanel&) = delete;
    BackgroundPanel& operator=(const BackgroundPanel&) = delete;

    void Render(const UiRenderContext& ctx) const override;

private:
    void BuildCache(const UiRenderContext& ctx) const;
    void ReleaseCache() const;

    mutable HDC cacheDc_ = nullptr;
    mutable HBITMAP cacheBitmap_ = nullptr;
    mutable HGDIOBJ cacheOldBitmap_ = nullptr;
    mutable int cacheWidth_ = 0;
    mutable int cacheHeight_ = 0;
    mutable float cacheScale_ = 0.0f;
};

}  // namespace vs::ui
