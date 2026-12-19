#pragma once

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/core/gdi_utils.h"
#include "ui/core/numeric_ranges.h"

namespace vs::detail {

// Small UI-independent helpers shared by the split App implementation files.

inline float Clamp01(float v) { return ui::numeric::Clamp01(v); }

inline float EaseOutCubic(float t) {
    const float u = 1.0f - Clamp01(t);
    return 1.0f - u * u * u;
}

inline double TToSpeed(float t) {
    return ui::numeric::SpeedFromNormalized(t);
}

inline float SliderT(const Gdiplus::RectF& track, float x) {
    constexpr float kSliderInset = 8.0f;
    const float usable = std::max(1.0f, track.Width - 2.0f * kSliderInset);
    return Clamp01((x - (track.X + kSliderInset)) / usable);
}

// Extracts the QuickJS source line from a "<custom>:line" / "<generator>:line"
// error message, or returns -1 when no line number is present.
int ParseErrorLineFromMessage(const std::string& utf8);

}  // namespace vs::detail
