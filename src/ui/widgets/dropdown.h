#pragma once

#include "ui/widgets/button.h"

namespace vs::ui {

// Dropdown trigger button: displays the current selection (its label) and a
// chevron. Clicking invokes the bound callback, which opens the popup menu.
class DropdownWidget : public ButtonWidget {
public:
    // True while the popup menu belonging to this trigger is shown.
    void SetOpen(bool open) { open_ = open; }

    void Render(const UiRenderContext& ctx) const override;

private:
    bool open_ = false;
};

}  // namespace vs::ui
