#pragma once

#include "ui/core/panel.h"

namespace vs::ui {

// "Data & Range" sidebar card: size slider, distribution dropdown, value range
// fields, sorting range fields and quick-action buttons.
class DataPanel : public Panel {
protected:
    void RenderContent(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
