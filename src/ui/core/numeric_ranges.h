#pragma once

#include <algorithm>
#include <cmath>

#include "config.h"
#include "sorting/sort_types.h"

namespace vs::ui::numeric {

// Shared, UI-independent numeric range rules for sliders and input fields.

constexpr int kMinSpeed = 2;
constexpr int kMaxSpeed = VISUALSORT_CONFIG_MAX_ANIMATION_SPEED;

inline int ClampSize(int size) {
    return std::clamp(size, kMinSize, kMaxSize);
}

inline int ClampValueBound(int value) {
    return std::clamp(value, kMinValue, kMaxValue);
}

inline int ClampIndexBound(int value, int size) {
    const int n = std::max(1, size);
    return std::clamp(value, 0, n - 1);
}

inline int ClampSpeed(int speed) {
    return std::clamp(speed, kMinSpeed, kMaxSpeed);
}

inline int ClampScriptMaxSteps(int steps) {
    return std::clamp(steps, kMinScriptMaxSteps, kMaxScriptMaxSteps);
}

inline int ClampScriptTimeoutMs(int timeoutMs) {
    return std::clamp(timeoutMs, kMinScriptTimeoutMs, kMaxScriptTimeoutMs);
}

// Editing the min/max value field clamps the input into [kMinValue, kMaxValue]
// and keeps valueMin <= valueMax by moving the opposite bound when needed.
inline void ApplyValueField(bool editingMin, int input, int& valueMin, int& valueMax) {
    const int value = ClampValueBound(input);
    if (editingMin) {
        valueMin = value;
        if (valueMax < valueMin) valueMax = valueMin;
    } else {
        valueMax = value;
        if (valueMin > valueMax) valueMin = valueMax;
    }
}

// Editing the L/R sorting-range field clamps the input into [0, size - 1] and
// keeps rangeL <= rangeR by moving the opposite bound when needed.
inline void ApplyIndexField(bool editingLeft, int size, int input, int& rangeL, int& rangeR) {
    const int value = ClampIndexBound(input, size);
    if (editingLeft) {
        rangeL = value;
        if (rangeR < rangeL) rangeR = rangeL;
    } else {
        rangeR = value;
        if (rangeL > rangeR) rangeL = rangeR;
    }
}

inline void ClampRangeToSize(int size, int& rangeL, int& rangeR) {
    const int n = std::max(1, size);
    rangeL = std::clamp(rangeL, 0, n - 1);
    rangeR = std::clamp(rangeR, 0, n - 1);
    if (rangeR < rangeL) rangeR = rangeL;
    if (rangeL > rangeR) rangeL = rangeR;
}

inline bool IsFullRange(int size, int rangeL, int rangeR) {
    return rangeL == 0 && rangeR == std::max(1, size) - 1;
}

// Resizes the array while keeping its sorting range valid. A full range grows
// or shrinks with the array; a partial range is clamped to the new bounds.
inline void ResizeRange(int oldSize, int newSize, int& rangeL, int& rangeR) {
    const int clampedSize = ClampSize(newSize);
    if (IsFullRange(oldSize, rangeL, rangeR)) {
        rangeL = 0;
        rangeR = clampedSize - 1;
    } else {
        ClampRangeToSize(clampedSize, rangeL, rangeR);
    }
}

inline float Clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

// Slider mappings for the data-size and playback-speed sliders.
inline int SizeFromNormalized(float t) {
    const float clamped = Clamp01(t);
    const int value = static_cast<int>(std::lround(kMinSize + clamped * (kMaxSize - kMinSize)));
    return ClampSize(value);
}

inline double SpeedFromNormalized(float t) {
    const float clamped = Clamp01(t);
    return static_cast<double>(kMinSpeed) *
           std::pow(static_cast<double>(kMaxSpeed) / static_cast<double>(kMinSpeed),
                    static_cast<double>(clamped));
}

inline int SpeedFromSliderPosition(float t) {
    return ClampSpeed(static_cast<int>(std::lround(SpeedFromNormalized(t))));
}

}  // namespace vs::ui::numeric
