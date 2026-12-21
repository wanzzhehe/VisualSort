#pragma once

#include "ui/core/ui_component.h"
#include "ui/widgets/chip.h"

namespace vs::ui {

// Top application bar: logo, title, QuickJS status badge and the sound toggle.
class HeaderPanel : public UiComponent {
public:
    HeaderPanel();

    SoundToggleWidget& SoundToggle() { return soundToggle_; }

    // Refreshes the sound toggle from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

    void Render(const UiRenderContext& ctx) const override;

private:
    SoundToggleWidget soundToggle_;
};

}  // namespace vs::ui
