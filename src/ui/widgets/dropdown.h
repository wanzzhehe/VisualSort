#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Dropdown trigger button: displays the current selection and a chevron.
class DropdownWidget : public UiComponent {
public:
    using UiComponent::Render;
    void Render(const UiRenderContext& ctx, const std::wstring& text, bool open) const;
};

}  // namespace vs::ui
