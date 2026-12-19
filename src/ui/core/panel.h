#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Base class for card-style panels. The rounded gradient card + soft shadow is
// rasterised once into an off-screen 32-bit premultiplied-alpha bitmap and then
// composited with AlphaBlend each frame (rebuilding only when size/DPI change).
class Panel : public UiComponent {
public:
    Panel() = default;
    ~Panel() override;
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;

    void Render(const UiRenderContext& ctx) const override;

protected:
    virtual void RenderContent(const UiRenderContext& ctx) const = 0;

private:
    void EnsureCache(const UiRenderContext& ctx) const;
    void ReleaseCache() const;

    mutable HDC cacheDc_ = nullptr;
    mutable HBITMAP cacheBitmap_ = nullptr;
    mutable HGDIOBJ cacheOldBitmap_ = nullptr;
    mutable int cacheWidth_ = 0;
    mutable int cacheHeight_ = 0;
    mutable float cacheScale_ = 0.0f;
};

}  // namespace vs::ui
