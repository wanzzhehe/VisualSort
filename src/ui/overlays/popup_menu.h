#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Dropdown popup list overlay. Draws above all panels so it is never clipped.
class PopupMenu : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
