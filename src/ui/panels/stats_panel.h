#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/stat_card.h"

namespace vs::ui {

// Row of four statistic cards. Composes four StatCardWidget (Panel subclasses).
class StatsPanel : public UiComponent {
public:
    void Render(const UiRenderContext& ctx) const override;

private:
    mutable StatCardWidget cards_[4];
};

}  // namespace vs::ui
