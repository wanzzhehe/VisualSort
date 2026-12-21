#pragma once

#include "ui/core/gdi_utils.h"
#include "ui/core/ui_types.h"

namespace vs::ui {

// Height of the header row that doubles as the custom window title bar
// (logical pixels): the window procedure reports this strip as HTCAPTION.
inline constexpr float kTitleBarHeight = 64.0f;

// Geometry snapshot of every widget for one layout pass. Owned by AppLayout
// (which fills it in Compute()) and passed to all UI components through
// UiRenderContext.
struct UiLayout {
    Gdiplus::RectF btnWinMin;
    Gdiplus::RectF btnWinMax;
    Gdiplus::RectF btnWinClose;
    Gdiplus::RectF stats[4];
    Gdiplus::RectF chart;
    Gdiplus::RectF playback;
    Gdiplus::RectF sidebarA;
    Gdiplus::RectF sidebarB;

    Gdiplus::RectF btnStart;
    Gdiplus::RectF btnStep;
    Gdiplus::RectF btnSkip;
    Gdiplus::RectF btnReset;
    Gdiplus::RectF btnRegen;
    Gdiplus::RectF barStyleRounded;
    Gdiplus::RectF barStyleSquare;
    Gdiplus::RectF btnSound;
    Gdiplus::RectF volumePopup;
    Gdiplus::RectF volumeTrack;
    Gdiplus::RectF quickJsBadge;
    Gdiplus::RectF btnFullRange;

    Gdiplus::RectF sliderSizeTrack;
    Gdiplus::RectF sliderSpeedTrack;

    Gdiplus::RectF ddDist;
    Gdiplus::RectF ddAlgo;
    Gdiplus::RectF ddSortPreset;
    Gdiplus::RectF ddGenPreset;
    Gdiplus::RectF btnImport;
    Gdiplus::RectF btnExport;
    Gdiplus::RectF btnExternalEdit;
    Gdiplus::RectF btnDebugPopup;
    Gdiplus::RectF btnDebugPauseToggle;
    Gdiplus::RectF btnGenApply;

    Gdiplus::RectF info;
    Gdiplus::RectF editor;
    Gdiplus::RectF api;

    Gdiplus::RectF debugPopup;
    Gdiplus::RectF debugClear;
    Gdiplus::RectF debugClose;

    Gdiplus::RectF tabBuiltin;
    Gdiplus::RectF tabJsSort;
    Gdiplus::RectF tabJsGenerator;
    Gdiplus::RectF fields[FieldCount];  // min, max, L, R, data size, playback speed
};

}  // namespace vs::ui
