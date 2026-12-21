#pragma once

#include "ui/core/panel.h"
#include "ui/widgets/button.h"

namespace vs::ui {

// Playback control card: start/step/skip/reset buttons, step counter, speed
// slider and the progress line. The buttons are persistent ButtonWidgets: the
// controller binds their callbacks once and clicks invoke them directly.
class PlaybackPanel : public Panel {
public:
    PlaybackPanel();

    ButtonWidget& StartButton() { return startButton_; }
    ButtonWidget& StepButton() { return stepButton_; }
    ButtonWidget& SkipButton() { return skipButton_; }
    ButtonWidget& ResetButton() { return resetButton_; }

    // Refreshes the buttons from the current frame (call before Render).
    void Update(const UiRenderContext& ctx);

protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    ButtonWidget startButton_;
    ButtonWidget stepButton_;
    ButtonWidget skipButton_;
    ButtonWidget resetButton_;
};

}  // namespace vs::ui
