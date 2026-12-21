#pragma once

#include <vector>

#include "ui/core/ui_context.h"

namespace vs::ui {

class ButtonWidget;

// Root of the UI component hierarchy. Every visual element (panels, widgets,
// overlays and the code editor) owns a rectangle and renders itself from the
// shared UiRenderContext.
//
// Components that host interactive children register them with AddButton();
// HitButton() then resolves a pointer position to the child that should
// receive the press, in registration (front-to-back) order.
class UiComponent {
public:
    virtual ~UiComponent() = default;

    const Gdiplus::RectF& Bounds() const { return bounds_; }
    virtual void SetBounds(const Gdiplus::RectF& bounds) { bounds_ = bounds; }
    bool Contains(float x, float y) const { return bounds_.Contains(x, y); }

    // Returns the first registered interactive child that is visible and
    // contains the point, or nullptr when the point misses every child.
    ButtonWidget* HitButton(float x, float y) const;
    // Refreshes the hovered state of every registered child from the frame's
    // pointer position (raising the children's OnHover callbacks). Owners call
    // this from their non-const per-frame Update() before rendering.
    void UpdateButtons(const UiRenderContext& ctx);

    // Default implementation is a no-op; widgets override this and render
    // themselves from their own state (see ButtonWidget / SliderWidget / ...).
    virtual void Render(const UiRenderContext& /*ctx*/) const {}

protected:
    // Registers an interactive child for hit testing.
    void AddButton(ButtonWidget& button) { buttons_.push_back(&button); }

    Gdiplus::RectF bounds_{};

private:
    std::vector<ButtonWidget*> buttons_;
};

}  // namespace vs::ui
