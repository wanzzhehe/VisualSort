#pragma once

#include "ui/core/ui_context.h"

namespace vs::ui {

// Icon IDs are also stored in view models (e.g. PlaybackModel::startIcon).
enum class Icon : int {
    None = 0,
    Play = 1,
    Pause = 2,
    Step = 3,
    Skip = 4,
    Reset = 5,
    Regen = 6,
    SpeakerOn = 8,
    SpeakerOff = 9
};

// Shared vector icon painter used by buttons and panels.
void DrawIcon(Gdiplus::Graphics& g, Icon icon, float cx, float cy, const Gdiplus::Color& color,
              bool primary = false);

// Statistic card icons: 0 = comparisons, 1 = accesses, 2 = assignments, 3 = swaps.
void DrawStatIcon(Gdiplus::Graphics& g, int index, float cx, float cy, const Gdiplus::Color& color);

}  // namespace vs::ui
