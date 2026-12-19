#pragma once

#include "ui/core/ui_context.h"

namespace vs::ui {

// Root of the UI component hierarchy. Every visual element (panels, widgets,
// overlays and the code editor) owns a rectangle and renders itself from the
// shared UiRenderContext.
class UiComponent {
public:
    virtual ~UiComponent() = default;

    const Gdiplus::RectF& Bounds() const { return bounds_; }
    virtual void SetBounds(const Gdiplus::RectF& bounds) { bounds_ = bounds; }
    bool Contains(float x, float y) const { return bounds_.Contains(x, y); }

    // Default implementation is a no-op; generic widgets overload this with
    // additional content parameters (see ButtonWidget / SliderWidget / ...).
    virtual void Render(const UiRenderContext& /*ctx*/) const {}

protected:
    Gdiplus::RectF bounds_{};
};

}  // namespace vs::ui
