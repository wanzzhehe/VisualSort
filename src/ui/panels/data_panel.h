#pragma once

#include "ui/core/panel.h"
#include "ui/widgets/button.h"
#include "ui/widgets/dropdown.h"

namespace vs::ui {

// "Data & Range" sidebar card: size slider, distribution dropdown, value range
// fields, sorting range fields and quick-action buttons.
class DataPanel : public Panel {
public:
    DataPanel();

    ButtonWidget& RegenButton() { return regenButton_; }
    ButtonWidget& FullRangeButton() { return fullRangeButton_; }
    DropdownWidget& DistributionDropdown() { return distDropdown_; }

    // Refreshes the interactive widgets from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    ButtonWidget regenButton_;
    ButtonWidget fullRangeButton_;
    DropdownWidget distDropdown_;
};

}  // namespace vs::ui
