#pragma once

#include "ui/core/gdi_utils.h"
#include "ui/core/ui_types.h"

namespace vs {

class VolumeControl;

// Composed layout controller: owns all widget rectangles and pure geometry
// hit-testing so App only coordinates layout updates and delegates queries.
class AppLayout {
public:
    void Compute(float logicalW, float logicalH, ui::SideTab activeTab, VolumeControl& volume);

    Gdiplus::RectF DropdownTrigger(ui::DropdownId id) const;
    Gdiplus::RectF PopupRect(ui::DropdownId id, int itemCount, float logicalH) const;
    bool HitSizeSlider(float x, float y) const;
    bool HitSpeedSlider(float x, float y) const;
    ui::ButtonId HitButton(float x, float y, ui::SideTab activeTab, const VolumeControl& volume) const;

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
    Gdiplus::RectF fields[ui::FieldCount];
};

}  // namespace vs
