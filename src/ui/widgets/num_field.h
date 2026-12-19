#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Editable numeric field used for range, data-size and playback-speed inputs.
class NumFieldWidget : public UiComponent {
public:
    using UiComponent::Render;
    void Render(const UiRenderContext& ctx, const std::wstring& text, bool editing,
                const std::wstring& editBuffer, bool selectAll) const;
};

}  // namespace vs::ui
