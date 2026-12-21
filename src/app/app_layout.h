#pragma once

#include "ui/core/gdi_utils.h"
#include "ui/core/ui_layout.h"
#include "ui/core/ui_types.h"

namespace vs {

// Composed layout controller: fills the shared UiLayout geometry snapshot and
// answers slider hit-test queries. It derives from UiLayout so the same object
// can be handed to the UI as-is (no per-frame field copy).
class AppLayout : public ui::UiLayout {
public:
    void Compute(float logicalW, float logicalH, ui::SideTab activeTab);

    bool HitSizeSlider(float x, float y) const;
    bool HitSpeedSlider(float x, float y) const;
};

}  // namespace vs
