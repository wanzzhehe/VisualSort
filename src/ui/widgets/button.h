#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/icon.h"

namespace vs::ui {

// Rounded push button with optional vector icon. Supports primary gradient and
// secondary outline styles as well as hover / pressed / disabled states.
class ButtonWidget : public UiComponent {
public:
    using UiComponent::Render;
    void Render(const UiRenderContext& ctx, ButtonId id, const std::wstring& label, bool primary,
                bool enabled, Icon icon) const;
};

}  // namespace vs::ui
