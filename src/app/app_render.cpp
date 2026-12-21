// Frame orchestration only: builds the view model from controller state and
// delegates drawing to the UI component tree in src/ui.
#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace vs {

using namespace Gdiplus;

namespace {

float EaseOutCubic(float t) {
    const float u = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - u * u * u;
}

std::wstring CollapseToSingleLine(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size());
    bool lastWasSpace = true;
    for (wchar_t ch : text) {
        const wchar_t c = (ch == L'\n' || ch == L'\r' || ch == L'\t') ? L' ' : ch;
        if (c == L' ') {
            if (!lastWasSpace) out.push_back(L' ');
            lastWasSpace = true;
        } else {
            out.push_back(c);
            lastWasSpace = false;
        }
    }
    while (!out.empty() && out.back() == L' ') out.pop_back();
    return out;
}

}  // namespace

void App::Render(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    // ---- Layout snapshot ---------------------------------------------------
    ui::UiLayout layout;
    for (int i = 0; i < 4; ++i) layout.stats[i] = layout_.stats[i];
    layout.chart = layout_.chart;
    layout.playback = layout_.playback;
    layout.sidebarA = layout_.sidebarA;
    layout.sidebarB = layout_.sidebarB;
    layout.btnStart = layout_.btnStart;
    layout.btnStep = layout_.btnStep;
    layout.btnSkip = layout_.btnSkip;
    layout.btnReset = layout_.btnReset;
    layout.btnRegen = layout_.btnRegen;
    layout.barStyleRounded = layout_.barStyleRounded;
    layout.barStyleSquare = layout_.barStyleSquare;
    const VolumeControl::Geometry& volumeGeometry = volume_.GetGeometry();
    layout.btnSound = volumeGeometry.button;
    layout.volumePopup = volumeGeometry.popup;
    layout.volumeTrack = volumeGeometry.track;
    layout.quickJsBadge = layout_.quickJsBadge;
    layout.btnFullRange = layout_.btnFullRange;
    layout.sliderSizeTrack = layout_.sliderSizeTrack;
    layout.sliderSpeedTrack = layout_.sliderSpeedTrack;
    layout.ddDist = layout_.ddDist;
    layout.ddAlgo = layout_.ddAlgo;
    layout.ddSortPreset = layout_.ddSortPreset;
    layout.ddGenPreset = layout_.ddGenPreset;
    layout.btnImport = layout_.btnImport;
    layout.btnExport = layout_.btnExport;
    layout.btnExternalEdit = layout_.btnExternalEdit;
    layout.btnDebugPopup = layout_.btnDebugPopup;
    layout.btnDebugPauseToggle = layout_.btnDebugPauseToggle;
    layout.btnGenApply = layout_.btnGenApply;
    layout.info = layout_.info;
    layout.editor = layout_.editor;
    layout.api = layout_.api;
    layout.debugPopup = layout_.debugPopup;
    layout.debugClear = layout_.debugClear;
    layout.debugClose = layout_.debugClose;
    layout.tabBuiltin = layout_.tabBuiltin;
    layout.tabJsSort = layout_.tabJsSort;
    layout.tabJsGenerator = layout_.tabJsGenerator;
    for (int i = 0; i < FieldCount; ++i) layout.fields[i] = layout_.fields[i];

    // ---- View model --------------------------------------------------------
    ui::UiModel model;
    model.header.audioAvailable = audio_.Available();
    model.header.audioEnabled = audio_.Enabled();
    model.stats.stats = stats_;

    {
        ui::ChartModel& c = model.chart;
        c.data = &currentData_;
        c.animFrom = &animFrom_;
        c.animTo = &animTo_;
        c.verifyMarks = &verifyMarks_;
        c.rangeL = rangeL_;
        c.rangeR = rangeR_;
        c.valueMin = cfg_.valueMin;
        c.valueMax = cfg_.valueMax;
        c.algorithmText = algoMode_ == AlgoMode::JavaScript ? DropdownDisplayText(DropdownId::SortPreset)
                                                            : DropdownDisplayText(DropdownId::Algorithm);
        c.distributionText = DropdownDisplayText(DropdownId::Distribution);
        c.state = state_;
        c.finalSorted = finalSorted_;
        c.verifying = verifying_;
        c.generatorError = IsGeneratorErrorActive();
        c.hasActiveStep = hasActiveStep_;
        c.activeStep = activeStep_;
        c.cornerStyle = barCornerStyle_;
        c.easedProgress = EaseOutCubic(AnimProgressAt(std::chrono::steady_clock::now()));
        c.maxValue = ChartMaxValue();
        if (IsGeneratorErrorActive()) {
            c.opText = L"自定义数据生成器执行失败 · 请查看右侧“JS 生成器”面板并修复脚本";
        } else if (state_ == PlayState::Error) {
            c.opText = errorMessage_.empty() ? L"执行失败" : CollapseToSingleLine(errorMessage_);
        } else if (state_ == PlayState::Completed) {
            if (verifying_) {
                c.opText = L"排序完成 · 正在从低到高校验位置… " + std::to_wstring(verifyVisited_) +
                           L" / " + std::to_wstring(verifyCount_);
            } else {
                c.opText = statusDetail_;
            }
        } else if (hasActiveStep_) {
            c.opText = activeOpText_;
        } else if (state_ == PlayState::Playing) {
            c.opText = L"正在执行排序…";
        } else if (state_ == PlayState::Paused) {
            c.opText = L"已暂停 · 点击“继续”或“单步”推进排序";
        } else {
            c.opText = L"准备就绪 · 选择算法与数据后点击“开始排序”（空格）";
        }

        Color opColor = Rgb(pal::Accent);
        if (IsGeneratorErrorActive() || state_ == PlayState::Error) {
            opColor = Rgb(pal::Red);
        } else if (state_ == PlayState::Completed) {
            if (verifying_) {
                opColor = Rgb(pal::Teal);
            } else {
                opColor = finalSorted_ ? Rgb(pal::Teal) : Rgb(pal::Red);
            }
        } else if (hasActiveStep_) {
            switch (activeStep_.type) {
                case StepType::Compare:
                case StepType::CompareValues:
                case StepType::CompareValue: opColor = Rgb(pal::Amber); break;
                case StepType::Access:       opColor = Rgb(pal::Cyan); break;
                case StepType::Assign:       opColor = Rgb(pal::Violet); break;
                case StepType::Swap:         opColor = Rgb(pal::Green); break;
                case StepType::DebugPause:   opColor = Rgb(pal::Amber); break;
            }
        }
        c.opColor = opColor;
    }

    {
        ui::PlaybackModel& p = model.playback;
        const bool genError = IsGeneratorErrorActive();
        p.state = state_;
        p.generatorError = genError;
        std::wstring startLabel = L"开始排序";
        int startIcon = 1;
        switch (state_) {
            case PlayState::Playing:   startLabel = L"暂停"; startIcon = 2; break;
            case PlayState::Paused:    startLabel = L"继续"; startIcon = 1; break;
            case PlayState::Completed: startLabel = L"重新播放"; startIcon = 1; break;
            case PlayState::Error:     startLabel = L"重试"; startIcon = 1; break;
            default:                   startLabel = L"开始排序"; startIcon = 1; break;
        }
        if (genError) {
            startLabel = L"重试生成";
            startIcon = 6;
        }
        p.startLabel = startLabel;
        p.startIcon = startIcon;
        p.generatorError = genError;
        p.canStep = !genError && (state_ == PlayState::Idle || state_ == PlayState::Paused);
        p.canSkip = !genError && (state_ == PlayState::Idle || state_ == PlayState::Paused ||
                                  state_ == PlayState::Playing);
        p.stepIndex = stepIndex_;
        p.stepCount = steps_.size();
        p.speedSps = speedSps_;
        p.sliderDrag = sliderDrag_;
    }

    {
        ui::DataModel& d = model.data;
        d.size = cfg_.size;
        d.valueMin = cfg_.valueMin;
        d.valueMax = cfg_.valueMax;
        d.rangeL = rangeL_;
        d.rangeR = rangeR_;
        d.distributionText = DistributionName(cfg_.distribution);
        d.sizeSliderActive = sliderDrag_ == SliderDrag::Size;
        d.editingField = fieldEditor_.EditingField();
        d.editBuffer = fieldEditor_.IsEditing() ? fieldEditor_.Buffer() : std::wstring();
        d.editSelectAll = fieldEditor_.SelectAll();
    }

    {
        ui::ScriptModel& s = model.script;
        s.activeTab = activeTab_;
        s.openDropdown = openDropdown_;
        s.sortEditor = &sortEditor_;
        s.genEditor = &genEditor_;
        s.algorithmText = DropdownDisplayText(DropdownId::Algorithm);
        s.sortPresetText = DropdownDisplayText(DropdownId::SortPreset);
        s.genPresetText = DropdownDisplayText(DropdownId::GeneratorPreset);
        s.builtinAlgo = builtinAlgo_;
        s.sortErrorActive = (state_ == PlayState::Error && !errorMessage_.empty());
        s.sortError = errorMessage_;
        s.generatorErrorActive = IsGeneratorErrorActive();
        s.generatorError = generatorError_;
        s.fileIoError = fileIoError_;
        s.customGenerator = (cfg_.distribution == Distribution::CustomJavaScript);
        s.scriptMaxSteps = scriptMaxSteps_;
        s.scriptTimeoutMs = scriptTimeoutMs_;
        s.debugPauseEnabled = debugPauseEnabled_;
    }

    model.volume.visible = volume_.PopupOpen() && openDropdown_ == DropdownId::None && audio_.Available();
    model.volume.volume = audio_.Volume();
    model.volume.dragging = volume_.Dragging();

    model.debug.visible = debugPopupVisible_;
    model.debug.text = &debugText_;
    model.debug.scrollLines = debugScrollLines_;
    model.debug.followTail = debugFollowTail_;

    std::vector<std::wstring> popupItems;
    if (openDropdown_ != DropdownId::None) {
        const int count = DropdownCount(openDropdown_);
        popupItems.reserve(static_cast<std::size_t>(count));
        for (int i = 0; i < count; ++i) popupItems.emplace_back(DropdownItem(openDropdown_, i));
        ui::PopupModel& p = model.popup;
        p.visible = true;
        p.items = &popupItems;
        p.selected = DropdownSelected(openDropdown_);
        p.hover = popupHover_;
        p.trigger = DropdownTriggerRect(openDropdown_);
        p.box = PopupRect(openDropdown_);
    }

    // Hover tooltip is shown only while no animation (playback / verification)
    // is running: values/highlights change every frame and hiding it keeps the
    // retained-backbuffer fast animation path available regardless of pointer position.
    if (mouseInside_ && state_ != PlayState::Playing && !verifying_ && chartHover_ >= 0 &&
        openDropdown_ == DropdownId::None && chartHover_ < static_cast<int>(currentData_.size())) {
        const int idx = chartHover_;
        std::wstring text = L"a[" + std::to_wstring(idx) + L"] = " +
                            std::to_wstring(currentData_[static_cast<std::size_t>(idx)]);
        if (idx < rangeL_ || idx > rangeR_) {
            text += L"  ·  排序范围外";
        } else if (verifyMarks_[static_cast<std::size_t>(idx)] == 2) {
            text += L"  ·  位置或数值错误";
        } else if (verifyMarks_[static_cast<std::size_t>(idx)] == 1) {
            text += L"  ·  已校验";
        }
        model.tooltip.visible = true;
        model.tooltip.text = std::move(text);
    }

    ui::UiRenderContext ctx{
        g,
        fonts_,
        mouseX_,
        mouseY_,
        mouseInside_,
        openDropdown_ != DropdownId::None,
        IsJsTabActive() ? static_cast<const void*>(&ActiveEditor()) : nullptr,
        caretBlinkVisible_,
        logicalW_,
        logicalH_,
        dpiScale_,
        liveResizing_,
        &layout,
        &model,
    };

    // ---- Render component tree (background -> panels -> overlays) ---------
    // During playback, the backbuffer is retained between frames. If nothing
    // except the animation state changed (no mouse/keyboard input, resize,
    // popup/tooltip or focus change), the background, header and sidebar panels
    // are still valid in the backbuffer, so only the dynamic panels are redrawn.
    // This cuts a playback frame roughly in half and leaves ample headroom for
    // steady 60 fps animation.
    const bool animationFrame = animationFramePending_;
    animationFramePending_ = false;
    const bool fastPlaybackFrame =
        IsAnimationRunning() && !fullRedrawPending_ &&
        openDropdown_ == DropdownId::None &&
        (!fieldEditor_.IsEditing() || fieldEditor_.EditingField() == FieldSpeed) && !liveResizing_ &&
        !model.tooltip.visible && !model.popup.visible;

    if (fastPlaybackFrame) {
        // A hover transition of the volume popover only needs the tiny overlay
        // region updated; keep the current animation frame untouched. Scheduled
        // animation frames always repaint the dynamic panels as usual.
        const bool panelsNeeded = animationFrame || !volume_.OverlayOnlyRedrawPending();
        volume_.ClearOverlayOnlyRedraw();
        if (panelsNeeded) {
            statsPanel_.Render(ctx);
            chartPanel_.SetBounds(layout.chart);
            chartPanel_.Update(ctx);
            chartPanel_.Render(ctx);
            playbackPanel_.SetBounds(layout.playback);
            playbackPanel_.Update(ctx);
            playbackPanel_.Render(ctx);
        }
        volume_.UpdateOverlay(g, ctx);
        if (debugPopupVisible_) {
            debugPopup_.SetBounds(layout.debugPopup);
            debugPopup_.Update(ctx);
            debugPopup_.Render(ctx);
        }
        return;
    }

    volume_.ClearOverlayOnlyRedraw();
    fullRedrawPending_ = false;
    backgroundPanel_.Render(ctx);
    headerPanel_.Update(ctx);
    headerPanel_.Render(ctx);
    statsPanel_.Render(ctx);

    chartPanel_.SetBounds(layout.chart);
    chartPanel_.Update(ctx);
    chartPanel_.Render(ctx);

    playbackPanel_.SetBounds(layout.playback);
    playbackPanel_.Update(ctx);
    playbackPanel_.Render(ctx);

    dataPanel_.SetBounds(layout.sidebarA);
    dataPanel_.Update(ctx);
    dataPanel_.Render(ctx);

    scriptPanel_.SetBounds(layout.sidebarB);
    scriptPanel_.Update(ctx);
    scriptPanel_.Render(ctx);

    if (model.tooltip.visible) tooltip_.Render(ctx);
    // Snapshot the freshly painted static scene beneath the volume popover so
    // later playback frames can update/restore it without a full redraw.
    volume_.InvalidateOverlay();
    volume_.UpdateOverlay(g, ctx);
    if (model.popup.visible) popupMenu_.Render(ctx);
    if (debugPopupVisible_) {
        debugPopup_.SetBounds(layout.debugPopup);
        debugPopup_.Update(ctx);
        debugPopup_.Render(ctx);
    }
}

}  // namespace vs
