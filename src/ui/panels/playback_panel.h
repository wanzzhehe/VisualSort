#pragma once

#include "ui/core/panel.h"

namespace vs::ui {

// Playback control card: start/step/skip/reset buttons, step counter, speed
// slider and the progress line. Composes ButtonWidget and SliderWidget.
class PlaybackPanel : public Panel {
protected:
    void RenderContent(const UiRenderContext& ctx) const override;
};

}  // namespace vs::ui
