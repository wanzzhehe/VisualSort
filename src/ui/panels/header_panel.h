#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Top application bar: logo, title, QuickJS status badge and the sound toggle.
class HeaderPanel : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
