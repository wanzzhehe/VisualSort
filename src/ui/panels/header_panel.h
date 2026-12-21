#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/chip.h"
#include "ui/widgets/window_button.h"

namespace vs::ui {

// Top application bar, which also serves as the custom-drawn window title bar:
// logo, title, QuickJS status badge, sound toggle and the caption buttons
// (minimize / maximize-restore / close) on one row. The empty parts of this
// row are reported to Windows as HTCAPTION so native moving, Aero Snap and
// double-click maximize keep working.
class HeaderPanel : public UiComponent {
public:
    HeaderPanel();

    SoundToggleWidget& SoundToggle() { return soundToggle_; }
    WindowButtonWidget& MinimizeButton() { return minimizeButton_; }
    WindowButtonWidget& MaximizeButton() { return maximizeButton_; }
    WindowButtonWidget& CloseButton() { return closeButton_; }

    // Refreshes the interactive controls from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

    void Render(const UiRenderContext& ctx) const override;

private:
    SoundToggleWidget soundToggle_;
    WindowButtonWidget minimizeButton_{WindowButtonWidget::Kind::Minimize};
    WindowButtonWidget maximizeButton_{WindowButtonWidget::Kind::Maximize};
    WindowButtonWidget closeButton_{WindowButtonWidget::Kind::Close};
};

}  // namespace vs::ui
