#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Floating window showing streamed Debug.Print / Debug.Println output.
class DebugPopup : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
