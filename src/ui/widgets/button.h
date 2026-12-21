#pragma once

#include <functional>
#include <string>

#include "ui/core/ui_component.h"
#include "ui/widgets/icon.h"

namespace vs::ui {

// Interactive push button, and base class of every other pointer-activated
// control (dropdown triggers, tabs, toggles).
//
// A ButtonWidget is a long-lived component rather than a per-frame drawing
// helper: its owner binds the event callbacks once (SetOnClick / SetOnPress /
// SetOnRelease / SetOnHover), keeps geometry / label / enabled state current,
// and the widget itself tracks the pressed and hovered state and raises the
// callbacks. Activation never depends on an external id -> action lookup.
//
// Interaction protocol (driven by the controller):
//   Press()        pointer went down inside the button  -> OnPress
//   Release(inside) pointer went up                    -> OnRelease, then OnClick
//                                                        when released inside
//   SetHovered(h)  pointer entered / left the button    -> OnHover
//   Click()        programmatic activation (keyboard)   -> OnClick
class ButtonWidget : public UiComponent {
public:
    using Callback = std::function<void()>;
    using HoverCallback = std::function<void(bool hovered)>;

    // ---- Event callbacks ----------------------------------------------------
    // Raised when the button is activated: released inside after a press, or
    // through Click(). Not raised while disabled or hidden.
    void SetOnClick(Callback callback) { onClick_ = std::move(callback); }
    // Raised when a pointer press is accepted by the button.
    void SetOnPress(Callback callback) { onPress_ = std::move(callback); }
    // Raised when the pointer is released after an accepted press, regardless
    // of whether the release happened inside the button.
    void SetOnRelease(Callback callback) { onRelease_ = std::move(callback); }
    // Raised with true when the pointer enters the button and with false when
    // it leaves. Hover state is tracked by the owner's per-frame Update() and
    // by SetHovered().
    void SetOnHover(HoverCallback callback) { onHover_ = std::move(callback); }

    // ---- Appearance / state -------------------------------------------------
    // The setters skip redundant assignments, so owners may call them every frame.
    void SetLabel(const std::wstring& label) {
        if (label_ != label) label_ = label;
    }
    void SetIcon(Icon icon) { icon_ = icon; }
    void SetPrimary(bool primary) { primary_ = primary; }
    void SetEnabled(bool enabled) { enabled_ = enabled; }
    // Hidden buttons are neither drawn nor hit-tested (e.g. controls that only
    // belong to another sidebar tab).
    void SetVisible(bool visible) { visible_ = visible; }

    const std::wstring& Label() const { return label_; }
    Icon GetIcon() const { return icon_; }
    bool Enabled() const { return enabled_; }
    bool Visible() const { return visible_; }
    bool IsPressedState() const { return pressed_; }
    bool IsHovered() const { return hovered_; }

    // Draws the rounded push-button face. Subclasses with their own look
    // override this and only reuse the interaction part.
    void Render(const UiRenderContext& ctx) const override;

    // ---- Pointer interaction ------------------------------------------------
    // True while the button can receive a press at the given point.
    bool HitTest(float x, float y) const { return visible_ && bounds_.Contains(x, y); }

    // Pointer went down inside the button. Returns false (and keeps the button
    // idle) when the button is disabled or hidden.
    bool Press();
    // Pointer went up after an accepted press. Raises OnRelease and, when the
    // release happened inside the button, OnClick.
    void Release(bool inside);
    // Updates the hovered state from the frame's pointer position and raises
    // OnHover when it changed.
    void TrackHover(const UiRenderContext& ctx);
    // Raises OnHover when the given state differs from the current one.
    void SetHovered(bool hovered);

    // The pressed face is only shown while the pointer is still over the
    // button, matching the release-inside activation rule.
    bool IsPressed(const UiRenderContext& ctx) const { return pressed_ && ctx.IsHover(bounds_); }

    // Programmatic activation (keyboard shortcuts): raises OnClick exactly like
    // a completed mouse click. No-op while disabled or hidden.
    void Click() const;

protected:
    // False when the button has nothing to draw (hidden or without geometry).
    bool HasFace() const { return visible_ && bounds_.Width > 0.0f && bounds_.Height > 0.0f; }

    std::wstring label_;
    Icon icon_ = Icon::None;
    bool primary_ = false;
    bool enabled_ = true;
    bool visible_ = true;
    bool pressed_ = false;
    bool hovered_ = false;

private:
    Callback onClick_;
    Callback onPress_;
    Callback onRelease_;
    HoverCallback onHover_;
};

}  // namespace vs::ui
