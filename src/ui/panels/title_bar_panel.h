#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/window_button.h"

namespace vs::ui {

// Custom-drawn window title bar replacing the native caption: mini app logo,
// window title and the minimize / maximize-restore / close buttons. The empty
// strip is reported to Windows as HTCAPTION by the window procedure so native
// moving, Aero Snap and double-click maximize keep working.
class TitleBarPanel : public UiComponent {
public:
    TitleBarPanel();

    WindowButtonWidget& MinimizeButton() { return minimizeButton_; }
    WindowButtonWidget& MaximizeButton() { return maximizeButton_; }
    WindowButtonWidget& CloseButton() { return closeButton_; }

    // Refreshes the caption buttons from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

    void Render(const UiRenderContext& ctx) const override;

private:
    WindowButtonWidget minimizeButton_{WindowButtonWidget::Kind::Minimize};
    WindowButtonWidget maximizeButton_{WindowButtonWidget::Kind::Maximize};
    WindowButtonWidget closeButton_{WindowButtonWidget::Kind::Close};
};

}  // namespace vs::ui
