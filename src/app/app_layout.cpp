#include "app/app.h"
#include "app/app_layout.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

#include "ui/core/numeric_ranges.h"

namespace vs {

using namespace Gdiplus;
using ui::FieldCount;
using ui::FieldL;
using ui::FieldMax;
using ui::FieldMin;
using ui::FieldR;
using ui::FieldSize;
using ui::FieldSpeed;
using ui::FieldMaxSteps;
using ui::FieldTimeout;
using ui::SideTab;

void App::OnResize(int physicalWidth, int physicalHeight, float dpiScale) {
    fullRedrawPending_ = true;
    dpiScale_ = std::max(0.5f, dpiScale);
    if (physicalWidth <= 0 || physicalHeight <= 0) return;
    logicalW_ = static_cast<float>(physicalWidth) / dpiScale_;
    logicalH_ = static_cast<float>(physicalHeight) / dpiScale_;
    if (logicalW_ < 320.0f || logicalH_ < 240.0f) return;
    UpdateLayout();
}

void App::SyncFieldTexts() {
    fieldEditor_.SetText(FieldMin, std::to_wstring(cfg_.valueMin));
    fieldEditor_.SetText(FieldMax, std::to_wstring(cfg_.valueMax));
    fieldEditor_.SetText(FieldL, std::to_wstring(rangeL_));
    fieldEditor_.SetText(FieldR, std::to_wstring(rangeR_));
    fieldEditor_.SetText(FieldSize, std::to_wstring(cfg_.size));
    fieldEditor_.SetText(FieldSpeed, std::to_wstring(static_cast<int>(std::lround(speedSps_))));
    fieldEditor_.SetText(FieldMaxSteps, std::to_wstring(scriptMaxSteps_));
    fieldEditor_.SetText(FieldTimeout, std::to_wstring(scriptTimeoutMs_));
}

void App::ClampRangesToSize() {
    ui::numeric::ClampRangeToSize(cfg_.size, rangeL_, rangeR_);
}

void AppLayout::Compute(float logicalW, float logicalH, ui::SideTab activeTab, VolumeControl& volume) {
    const float W = logicalW;
    const float H = logicalH;
    const float margin = 18.0f;
    const float gap = 14.0f;
    const float top = 76.0f;
    const float bottom = H - margin;

    const float sidebarW = std::clamp(W * 0.285f, 390.0f, 420.0f);
    const float leftX = margin;
    const float leftW = std::max(600.0f, W - 2.0f * margin - gap - sidebarW);
    const float sidebarX = leftX + leftW + gap;

    // Statistic cards.
    const float statGap = 12.0f;
    const float statW = (leftW - 3.0f * statGap) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        stats[i] = RectF(leftX + static_cast<float>(i) * (statW + statGap), top, statW, 86.0f);
    }

    // Playback bar and chart card.
    playback = RectF(leftX, bottom - 84.0f, leftW, 84.0f);
    const float chartY = top + 86.0f + 14.0f;
    chart = RectF(leftX, chartY, leftW, playback.Y - gap - chartY);

    // Bar corner-style toggle in the chart header (reserved 96px for the state badge).
    {
        const float segW = 50.0f;
        const float segH = 24.0f;
        const float toggleRight = chart.GetRight() - 20.0f - 96.0f - 12.0f;
        barStyleRounded = RectF(toggleRight - 2.0f * segW - 2.0f, chart.Y + 15.0f, segW, segH);
        barStyleSquare = RectF(barStyleRounded.GetRight() + 2.0f, chart.Y + 15.0f, segW, segH);
    }

    // Header controls + volume popover geometry (owned by VolumeControl).
    const RectF soundButton(W - margin - 112.0f, 15.0f, 112.0f, 34.0f);
    const float volumeW = 196.0f;
    const float volumeH = 50.0f;
    const RectF volumePopup(soundButton.GetRight() - volumeW, soundButton.GetBottom() + 7.0f,
                            volumeW, volumeH);
    const RectF volumeTrack(volumePopup.X + 40.0f, volumePopup.Y + 22.0f, 100.0f, 6.0f);
    volume.SetGeometry(VolumeControl::Geometry{soundButton, volumePopup, volumeTrack});
    quickJsBadge = RectF(soundButton.X - 10.0f - 162.0f, 15.0f, 162.0f, 34.0f);

    // Sidebar cards.
    sidebarA = RectF(sidebarX, top, sidebarW, 238.0f);
    const float cardBY = sidebarA.GetBottom() + 14.0f;
    sidebarB = RectF(sidebarX, cardBY, sidebarW, bottom - cardBY);

    // Playback bar buttons.
    const float playPad = 16.0f;
    const float buttonY = playback.Y + 14.0f;
    const float buttonH = 44.0f;
    float px = playback.X + playPad;
    btnStart = RectF(px, buttonY, 132.0f, buttonH);
    px += 132.0f + 8.0f;
    btnStep = RectF(px, buttonY, 86.0f, buttonH);
    px += 86.0f + 8.0f;
    btnSkip = RectF(px, buttonY, 98.0f, buttonH);
    px += 98.0f + 8.0f;
    btnReset = RectF(px, buttonY, 84.0f, buttonH);

    const float speedW = std::clamp(playback.Width * 0.24f, 190.0f, 250.0f);
    const float speedX = playback.GetRight() - playPad - speedW;
    sliderSpeedTrack = RectF(speedX, playback.Y + 51.0f, speedW, 6.0f);
    const float speedFieldW = 58.0f;
    fields[FieldSpeed] =
        RectF(sliderSpeedTrack.GetRight() - speedFieldW, playback.Y + 8.0f, speedFieldW, 26.0f);

    // Data & range card.
    const float ax = sidebarA.X + 16.0f;
    const float aw = sidebarA.Width - 32.0f;
    const float ay = sidebarA.Y;
    btnRegen = RectF(sidebarA.GetRight() - 16.0f - 96.0f, ay + 9.0f, 96.0f, 28.0f);
    sliderSizeTrack = RectF(ax, ay + 68.0f, aw, 6.0f);
    const float sizeFieldW = 58.0f;
    const float sizeUnitW = 42.0f;
    fields[FieldSize] =
        RectF(ax + aw - sizeUnitW - sizeFieldW, ay + 38.0f, sizeFieldW, 26.0f);

    const float ctrlY = ay + 110.0f;
    const float valueFieldW = 54.0f;
    const float sepW = 10.0f;
    const float innerGap = 8.0f;
    const float valuePartW = valueFieldW * 2.0f + innerGap * 2.0f + sepW + 14.0f;
    const float distW = std::max(100.0f, aw - valuePartW);
    ddDist = RectF(ax, ctrlY, distW, 34.0f);
    const float vx = ax + distW + 14.0f;
    fields[FieldMin] = RectF(vx, ctrlY, valueFieldW, 34.0f);
    fields[FieldMax] = RectF(vx + valueFieldW + innerGap + sepW + innerGap, ctrlY, valueFieldW, 34.0f);

    btnFullRange = RectF(sidebarA.GetRight() - 16.0f - 54.0f, ay + 154.0f, 54.0f, 26.0f);
    const float rangeCtrlY = ay + 188.0f;
    fields[FieldL] = RectF(ax, rangeCtrlY, 58.0f, 34.0f);
    fields[FieldR] = RectF(ax + 58.0f + 20.0f, rangeCtrlY, 58.0f, 34.0f);

    // Algorithm & scripts card (three editor tabs).
    const float bx = sidebarB.X + 16.0f;
    const float bw = sidebarB.Width - 32.0f;
    const float by = sidebarB.Y;
    const float tabY = by + 44.0f;
    const float tabW = (bw - 12.0f) / 3.0f;
    tabBuiltin = RectF(bx, tabY, tabW, 34.0f);
    tabJsSort = RectF(bx + (tabW + 6.0f), tabY, tabW, 34.0f);
    tabJsGenerator = RectF(bx + (tabW + 6.0f) * 2.0f, tabY, tabW, 34.0f);

    const float labelY = tabY + 34.0f + 9.0f;
    const float ddY = tabY + 34.0f + 30.0f;
    ddAlgo = RectF(bx, ddY, bw, 34.0f);

    // JS sort row: [preset dropdown] [导入] [导出]
    ddSortPreset = RectF(bx, ddY, bw - 116.0f, 34.0f);
    // JS generator row: [preset dropdown] [导入] [导出] [生成]
    ddGenPreset = RectF(bx, ddY, bw - 162.0f, 34.0f);
    btnImport = RectF();
    btnExport = RectF();
    const float settingsY = ddY + 34.0f + 8.0f;
    fields[FieldMaxSteps] = RectF();
    fields[FieldTimeout] = RectF();
    btnExternalEdit = RectF();
    btnDebugPopup = RectF();
    btnDebugPauseToggle = RectF();
    btnGenApply = RectF();
    auto layoutScriptLimits = [&]() {
        fields[FieldMaxSteps] = RectF(bx + 48.0f, settingsY, 70.0f, 26.0f);
        const float label2X = fields[FieldMaxSteps].GetRight() + 10.0f;
        fields[FieldTimeout] = RectF(label2X + 50.0f, settingsY, 60.0f, 26.0f);
    };
    if (activeTab == SideTab::JsSort) {
        layoutScriptLimits();
        btnDebugPauseToggle = RectF(bx + bw - 104.0f, settingsY, 104.0f, 26.0f);
        btnExternalEdit = RectF(bx + bw - 78.0f, labelY - 2.0f, 78.0f, 20.0f);
        btnDebugPopup = RectF(btnExternalEdit.X - 6.0f - 78.0f, labelY - 2.0f, 78.0f, 20.0f);
        btnExport = RectF(bx + bw - 52.0f, ddY, 52.0f, 34.0f);
        btnImport = RectF(btnExport.X - 6.0f - 52.0f, ddY, 52.0f, 34.0f);
        ddSortPreset = RectF(bx, ddY, btnImport.X - 6.0f - bx, 34.0f);
    } else if (activeTab == SideTab::JsGenerator) {
        layoutScriptLimits();
        btnExternalEdit = RectF(bx + bw - 78.0f, labelY - 2.0f, 78.0f, 20.0f);
        btnDebugPopup = RectF(btnExternalEdit.X - 6.0f - 78.0f, labelY - 2.0f, 78.0f, 20.0f);
        btnGenApply = RectF(bx + bw - 48.0f, ddY, 48.0f, 34.0f);
        btnExport = RectF(btnGenApply.X - 6.0f - 48.0f, ddY, 48.0f, 34.0f);
        btnImport = RectF(btnExport.X - 6.0f - 48.0f, ddY, 48.0f, 34.0f);
        ddGenPreset = RectF(bx, ddY, btnImport.X - 6.0f - bx, 34.0f);
    }

    const float infoY = ddY + 34.0f + 12.0f;
    info = RectF(bx, infoY, bw, std::max(60.0f, sidebarB.GetBottom() - 16.0f - infoY));

    const float editorY = activeTab == SideTab::Builtin ? ddY + 34.0f + 10.0f
                                                        : settingsY + 26.0f + 8.0f;
    api = RectF(bx, sidebarB.GetBottom() - 16.0f - 84.0f, bw, 84.0f);
    const float editorH = std::max(56.0f, api.Y - 10.0f - editorY);
    editor = RectF(bx, editorY, bw, editorH);

    // Floating debug output popup window (opened from the JS tab button), centred over the app.
    const float debugW = std::clamp(W * 0.52f, 500.0f, 720.0f);
    const float debugH = std::clamp(H * 0.50f, 280.0f, 460.0f);
    debugPopup = RectF((W - debugW) * 0.5f, (H - debugH) * 0.5f, debugW, debugH);
    debugClose = RectF(debugPopup.GetRight() - 16.0f - 72.0f, debugPopup.Y + 12.0f, 72.0f, 28.0f);
    debugClear = RectF(debugClose.X - 8.0f - 64.0f, debugPopup.Y + 12.0f, 64.0f, 28.0f);
}


void App::UpdateLayout() {
    layout_.Compute(logicalW_, logicalH_, activeTab_, volume_);
    sortEditor_.SetBounds(layout_.editor);
    genEditor_.SetBounds(layout_.editor);
}

App::ChartGeom App::GetChartGeom() const {
    ChartGeom c;
    const int n = std::max(1, static_cast<int>(currentData_.size()));
    c.plotLeft = layout_.chart.X + 58.0f;
    c.plotRight = layout_.chart.GetRight() - 20.0f;
    c.slotWidth = (c.plotRight - c.plotLeft) / static_cast<float>(n);
    c.showValues = n <= 30;
    c.laneTop = layout_.chart.Y + 100.0f;
    c.barTopLimit = c.laneTop + 28.0f + (c.showValues ? 18.0f : 0.0f);
    c.barsBottom = layout_.chart.GetBottom() - 38.0f;
    if (c.barsBottom - c.barTopLimit < 70.0f) {
        c.barTopLimit = c.barsBottom - 70.0f;
    }
    c.maxBarHeight = std::max(20.0f, c.barsBottom - c.barTopLimit);
    return c;
}

float App::ChartMaxValue() const {
    int maxValue = cfg_.valueMax;
    for (int v : currentData_) maxValue = std::max(maxValue, v);
    return static_cast<float>(std::max(1, maxValue));
}

int App::DropdownCount(DropdownId id) const {
    switch (id) {
        case DropdownId::Distribution:   return kDistributionCount + 1;  // built-ins + custom JS generator
        case DropdownId::Algorithm:      return kBuiltinCount;
        case DropdownId::SortPreset:     return JsSortPresetCount();
        case DropdownId::GeneratorPreset: return JsGeneratorPresetCount();
        default:                         return 0;
    }
}

int App::DropdownSelected(DropdownId id) const {
    switch (id) {
        case DropdownId::Distribution:    return static_cast<int>(cfg_.distribution);
        case DropdownId::Algorithm:       return builtinAlgo_;
        case DropdownId::SortPreset:      return jsPreset_;
        case DropdownId::GeneratorPreset: return genPreset_;
        default:                          return 0;
    }
}

const wchar_t* App::DropdownItem(DropdownId id, int index) const {
    switch (id) {
        case DropdownId::Distribution:
            return DistributionName(static_cast<Distribution>(index));
        case DropdownId::Algorithm:
            return GetAlgoInfo(static_cast<BuiltinAlgorithm>(index)).name;
        case DropdownId::SortPreset:
            return GetJsSortPreset(index).name;
        case DropdownId::GeneratorPreset:
            return GetJsGeneratorPreset(index).name;
        default:
            return L"";
    }
}

std::wstring App::DropdownDisplayText(DropdownId id) const {
    switch (id) {
        case DropdownId::Distribution:
            return DistributionName(cfg_.distribution);
        case DropdownId::Algorithm:
            return GetAlgoInfo(static_cast<BuiltinAlgorithm>(
                                   std::clamp(builtinAlgo_, 0, kBuiltinCount - 1))).name;
        case DropdownId::SortPreset:
            if (jsPreset_ >= 0) return GetJsSortPreset(jsPreset_).name;
            return sortScriptDisplayName_.empty() ? L"自定义脚本"
                                                  : L"外部脚本：" + sortScriptDisplayName_;
        case DropdownId::GeneratorPreset:
            if (genPreset_ >= 0) return GetJsGeneratorPreset(genPreset_).name;
            return genScriptDisplayName_.empty() ? L"自定义生成器"
                                                 : L"外部生成器：" + genScriptDisplayName_;
        default:
            return L"";
    }
}

namespace {

ui::ButtonId FieldButtonId(int index) {
    static constexpr ui::ButtonId kFieldButtons[ui::FieldCount] = {
        ui::ButtonId::FieldMin, ui::ButtonId::FieldMax, ui::ButtonId::FieldL,
        ui::ButtonId::FieldR, ui::ButtonId::FieldSize, ui::ButtonId::FieldSpeed,
        ui::ButtonId::FieldMaxSteps, ui::ButtonId::FieldTimeout};
    return index >= 0 && index < ui::FieldCount ? kFieldButtons[index] : ui::ButtonId::None;
}

}  // namespace

RectF AppLayout::DropdownTrigger(ui::DropdownId id) const {
    switch (id) {
        case ui::DropdownId::Distribution:    return ddDist;
        case ui::DropdownId::Algorithm:       return ddAlgo;
        case ui::DropdownId::SortPreset:      return ddSortPreset;
        case ui::DropdownId::GeneratorPreset: return ddGenPreset;
        default:                              return RectF();
    }
}

RectF AppLayout::PopupRect(ui::DropdownId id, int itemCount, float logicalH) const {
    const RectF trigger = DropdownTrigger(id);
    const float itemH = 34.0f;
    const float height = static_cast<float>(itemCount) * itemH + 8.0f;
    float y = trigger.GetBottom() + 5.0f;
    if (y + height > logicalH - 8.0f) y = trigger.Y - 5.0f - height;
    y = std::clamp(y, 8.0f, std::max(8.0f, logicalH - 8.0f - height));
    return RectF(trigger.X, y, trigger.Width, height);
}

bool AppLayout::HitSizeSlider(float x, float y) const {
    return x >= sliderSizeTrack.X - 10.0f && x <= sliderSizeTrack.GetRight() + 10.0f &&
           y >= sliderSizeTrack.Y - 14.0f && y <= sliderSizeTrack.GetBottom() + 14.0f;
}

bool AppLayout::HitSpeedSlider(float x, float y) const {
    return x >= sliderSpeedTrack.X - 10.0f && x <= sliderSpeedTrack.GetRight() + 10.0f &&
           y >= sliderSpeedTrack.Y - 14.0f && y <= sliderSpeedTrack.GetBottom() + 14.0f;
}

ui::ButtonId AppLayout::HitButton(float x, float y, ui::SideTab activeTab, const VolumeControl& volume) const {
    if (volume.HitButton(x, y)) return ui::ButtonId::Sound;
    if (btnStart.Contains(x, y)) return ui::ButtonId::Start;
    if (btnStep.Contains(x, y)) return ui::ButtonId::Step;
    if (btnSkip.Contains(x, y)) return ui::ButtonId::Skip;
    if (btnReset.Contains(x, y)) return ui::ButtonId::Reset;
    if (btnRegen.Contains(x, y)) return ui::ButtonId::Regen;
    if (btnFullRange.Contains(x, y)) return ui::ButtonId::FullRange;
    if (barStyleRounded.Contains(x, y)) return ui::ButtonId::BarStyleRounded;
    if (barStyleSquare.Contains(x, y)) return ui::ButtonId::BarStyleSquare;
    if (tabBuiltin.Contains(x, y)) return ui::ButtonId::TabBuiltin;
    if (tabJsSort.Contains(x, y)) return ui::ButtonId::TabJsSort;
    if (tabJsGenerator.Contains(x, y)) return ui::ButtonId::TabJsGenerator;
    if (ddDist.Contains(x, y)) return ui::ButtonId::DropdownDist;

    if (activeTab == ui::SideTab::Builtin) {
        if (ddAlgo.Contains(x, y)) return ui::ButtonId::DropdownAlgo;
    } else {
        if (activeTab == ui::SideTab::JsSort) {
            if (ddSortPreset.Contains(x, y)) return ui::ButtonId::DropdownSortPreset;
            if (btnDebugPauseToggle.Contains(x, y)) return ui::ButtonId::DebugPauseToggle;
        } else {
            if (ddGenPreset.Contains(x, y)) return ui::ButtonId::DropdownGenPreset;
            if (btnGenApply.Contains(x, y)) return ui::ButtonId::ApplyGenerator;
        }
        if (btnExternalEdit.Contains(x, y)) return ui::ButtonId::ExternalEdit;
        if (btnDebugPopup.Contains(x, y)) return ui::ButtonId::DebugOpen;
        if (btnImport.Contains(x, y)) return ui::ButtonId::ImportScript;
        if (btnExport.Contains(x, y)) return ui::ButtonId::ExportScript;
        if (editor.Contains(x, y)) return ui::ButtonId::Editor;
    }

    for (int i = 0; i < ui::FieldCount; ++i) {
        if (fields[i].Contains(x, y)) return FieldButtonId(i);
    }
    return ui::ButtonId::None;
}

RectF App::DropdownTriggerRect(DropdownId id) const {
    return layout_.DropdownTrigger(id);
}

RectF App::PopupRect(DropdownId id) const {
    return layout_.PopupRect(id, DropdownCount(id), logicalH_);
}

int App::PopupItemAt(float x, float y) const {
    if (openDropdown_ == DropdownId::None) return -1;
    const RectF box = PopupRect(openDropdown_);
    if (x < box.X || x > box.GetRight() || y < box.Y + 4.0f || y >= box.GetBottom() - 4.0f) return -1;
    const int index = static_cast<int>((y - (box.Y + 4.0f)) / 34.0f);
    if (index < 0 || index >= DropdownCount(openDropdown_)) return -1;
    return index;
}

App::ButtonId App::HitButton(float x, float y) const {
    if (debugPopupVisible_ && layout_.debugPopup.Contains(x, y)) {
        if (layout_.debugClose.Contains(x, y)) return ButtonId::DebugClose;
        if (layout_.debugClear.Contains(x, y)) return ButtonId::DebugClear;
        return ButtonId::None;
    }
    if (openDropdown_ != DropdownId::None) return ButtonId::None;
    return layout_.HitButton(x, y, activeTab_, volume_);
}

HCURSOR App::CursorAt(float x, float y) const {
    if (openDropdown_ != DropdownId::None) {
        return LoadCursorW(nullptr, PopupItemAt(x, y) >= 0 ? IDC_HAND : IDC_ARROW);
    }
    if (audio_.Available() &&
        (volume_.HitButton(x, y) || (volume_.PopupOpen() && volume_.HitSlider(x, y)))) {
        return LoadCursorW(nullptr, IDC_HAND);
    }
    if (IsJsTabActive() && layout_.editor.Contains(x, y)) {
        return LoadCursorW(nullptr, IDC_IBEAM);
    }
    for (int i = 0; i < FieldCount; ++i) {
        if (layout_.fields[i].Contains(x, y)) return LoadCursorW(nullptr, IDC_IBEAM);
    }
    if (layout_.HitSizeSlider(x, y) || layout_.HitSpeedSlider(x, y)) return LoadCursorW(nullptr, IDC_HAND);
    if (HitButton(x, y) != ButtonId::None) return LoadCursorW(nullptr, IDC_HAND);
    return LoadCursorW(nullptr, IDC_ARROW);
}

}  // namespace vs