#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Floating tooltip shown while hovering a bar in the chart.
class Tooltip : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
