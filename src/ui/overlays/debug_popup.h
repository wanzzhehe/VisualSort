#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/button.h"

namespace vs::ui {

// Floating window showing streamed Debug.Print / Debug.Println output.
class DebugPopup : public UiComponent {
public:
    // Layout metrics shared with the controller's wheel-scroll math.
    static constexpr float kLineHeight = 17.0f;
    static constexpr float kContentTop = 56.0f;
    static constexpr float kBottomPad = 16.0f;
    static constexpr float kTextInset = 8.0f;

    DebugPopup();

    ButtonWidget& ClearButton() { return clearButton_; }
    ButtonWidget& CloseButton() { return closeButton_; }

    // Refreshes the popup's buttons from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

    void Render(const UiRenderContext& ctx) const override;

private:
    ButtonWidget clearButton_;
    ButtonWidget closeButton_;
};

}  // namespace vs::ui
