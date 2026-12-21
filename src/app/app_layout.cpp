#include "app/app.h"
#include "app/app_layout.h"

#include <algorithm>
#include <cmath>

#include "ui/core/chart_metrics.h"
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

void AppLayout::Compute(float logicalW, float logicalH, ui::SideTab activeTab) {
    const float W = logicalW;
    const float H = logicalH;
    const float margin = 10.0f;
    const float gap = 14.0f;
    const float top = 76.0f;
    const float bottom = H - margin;

    // Caption buttons of the custom title bar (right end of the header row).
    const float winBtnW = 46.0f;
    const float winBtnH = 34.0f;
    const float winBtnY = 15.0f;
    btnWinClose = RectF(W - winBtnW, winBtnY, winBtnW, winBtnH);
    btnWinMax = RectF(W - 2.0f * winBtnW, winBtnY, winBtnW, winBtnH);
    btnWinMin = RectF(W - 3.0f * winBtnW, winBtnY, winBtnW, winBtnH);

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

    // Header controls + volume popover geometry. The header row also hosts the
    // caption buttons at its right end, so the status badges sit to their left.
    const float headerRight = btnWinMin.X - 10.0f;
    btnSound = RectF(headerRight - 112.0f, 15.0f, 112.0f, 34.0f);
    const float volumeW = 196.0f;
    const float volumeH = 50.0f;
    volumePopup = RectF(btnSound.GetRight() - volumeW, btnSound.GetBottom() + 7.0f, volumeW, volumeH);
    volumeTrack = RectF(volumePopup.X + 40.0f, volumePopup.Y + 22.0f, 100.0f, 6.0f);
    quickJsBadge = RectF(btnSound.X - 10.0f - 162.0f, 15.0f, 162.0f, 34.0f);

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
    layout_.Compute(logicalW_, logicalH_, activeTab_);
    volume_.SetGeometry(VolumeControl::Geometry{layout_.btnSound, layout_.volumePopup, layout_.volumeTrack});
}

ui::ChartGeometry App::GetChartGeom() const {
    return ui::ComputeChartGeometry(layout_.chart, static_cast<int>(currentData_.size()));
}

float App::ChartMaxValue() const {
    int maxValue = cfg_.valueMax;
    for (int v : currentData_) maxValue = std::max(maxValue, v);
    return static_cast<float>(std::max(1, maxValue));
}

std::wstring App::SortScriptLabel() const {
    if (jsPreset_ >= 0) return GetJsSortPreset(jsPreset_).name;
    return sortScriptDisplayName_.empty() ? L"自定义脚本" : L"外部脚本：" + sortScriptDisplayName_;
}

std::wstring App::GeneratorScriptLabel() const {
    if (genPreset_ >= 0) return GetJsGeneratorPreset(genPreset_).name;
    return genScriptDisplayName_.empty() ? L"自定义生成器" : L"外部生成器：" + genScriptDisplayName_;
}

bool AppLayout::HitSizeSlider(float x, float y) const {
    return x >= sliderSizeTrack.X - 10.0f && x <= sliderSizeTrack.GetRight() + 10.0f &&
           y >= sliderSizeTrack.Y - 14.0f && y <= sliderSizeTrack.GetBottom() + 14.0f;
}

bool AppLayout::HitSpeedSlider(float x, float y) const {
    return x >= sliderSpeedTrack.X - 10.0f && x <= sliderSpeedTrack.GetRight() + 10.0f &&
           y >= sliderSpeedTrack.Y - 14.0f && y <= sliderSpeedTrack.GetBottom() + 14.0f;
}

ui::ButtonWidget* App::HitButton(float x, float y) const {
    // Topmost layers first: the debug popup swallows the pointer over its body.
    if (debugPopupVisible_) {
        if (ui::ButtonWidget* button = debugPopup_.HitButton(x, y)) return button;
        if (layout_.debugPopup.Contains(x, y)) return nullptr;
    }
    if (openDropdown_) return nullptr;
    if (ui::ButtonWidget* button = headerPanel_.HitButton(x, y)) return button;
    if (ui::ButtonWidget* button = chartPanel_.HitButton(x, y)) return button;
    if (ui::ButtonWidget* button = playbackPanel_.HitButton(x, y)) return button;
    if (ui::ButtonWidget* button = dataPanel_.HitButton(x, y)) return button;
    return scriptPanel_.HitButton(x, y);
}

bool App::IsTitleBarClientArea(float x, float y) const {
    if (headerPanel_.HitButton(x, y) != nullptr) return true;
    if (audio_.Available() && volume_.PopupOpen()) {
        // The open volume popup and the corridor between it and the sound
        // toggle must stay client-side even though they overlap the draggable
        // title bar strip (otherwise moving onto the popup hits HTCAPTION and
        // raises WM_MOUSELEAVE, closing the popover).
        const RectF& popup = layout_.volumePopup;
        const RectF& button = layout_.btnSound;
        return x >= popup.X && x <= popup.GetRight() && y >= button.Y && y <= popup.GetBottom();
    }
    return false;
}

HCURSOR App::CursorAt(float x, float y) const {
    if (openDropdown_) {
        return LoadCursorW(nullptr, openDropdown_->ItemAt(x, y) >= 0 ? IDC_HAND : IDC_ARROW);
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
    if (HitButton(x, y) != nullptr) return LoadCursorW(nullptr, IDC_HAND);
    return LoadCursorW(nullptr, IDC_ARROW);
}

}  // namespace vs