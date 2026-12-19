#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Volume slider popover shown below the sound toggle while the pointer is over
// the toggle or inside this popover. Composes Icon drawing and SliderWidget.
class VolumePopup : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
