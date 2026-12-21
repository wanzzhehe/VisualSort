#pragma once

#include "ui/widgets/button.h"

namespace vs::ui {

// Caption button of the custom-drawn window title bar. Draws a flat hover
// highlight and a vector glyph (minimize / maximize-restore / close).
class WindowButtonWidget : public ButtonWidget {
public:
    enum class Kind { Minimize, Maximize, Close };

    explicit WindowButtonWidget(Kind kind) : kind_(kind) {}

    // Maximize button shows the "restore" glyph while the window is maximized.
    void SetRestoreGlyph(bool restore) { restore_ = restore; }

    void Render(const UiRenderContext& ctx) const override;

private:
    Kind kind_;
    bool restore_ = false;
};

}  // namespace vs::ui
