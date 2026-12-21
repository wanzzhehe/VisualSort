#pragma once

#include "ui/widgets/button.h"

namespace vs::ui {

// Chip-style toggle controls. They reuse ButtonWidget's callback and pressed
// handling and only replace the face: the owner keeps the selected / on state
// current and binds one callback for the click.

// Selectable chip for exclusive-choice groups: the sidebar tabs (Style::Tab)
// and the bar corner-style switch (Style::Segment).
class ChipWidget : public ButtonWidget {
public:
    enum class Style { Tab, Segment };

    explicit ChipWidget(Style style) : style_(style) {}

    void SetSelected(bool selected) { selected_ = selected; }

    void Render(const UiRenderContext& ctx) const override;

private:
    Style style_;
    bool selected_ = false;
};

// Pill with a leading label and a trailing on/off switch (Debug.Pause toggle).
class SwitchChipWidget : public ButtonWidget {
public:
    void SetOn(bool on) { on_ = on; }

    void Render(const UiRenderContext& ctx) const override;

private:
    bool on_ = false;
};

// Sound toggle pill in the header bar. Enabled means an audio device exists;
// "on" means sound is currently enabled. The label and icon follow both.
class SoundToggleWidget : public ButtonWidget {
public:
    void SetOn(bool on) { on_ = on; }

    void Render(const UiRenderContext& ctx) const override;

private:
    bool on_ = false;
};

}  // namespace vs::ui
