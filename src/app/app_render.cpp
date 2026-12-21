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

    // ---- View model --------------------------------------------------------
    ui::UiModel model;
    model.header.audioAvailable = audio_.Available();
    model.header.audioEnabled = audio_.Enabled();
    model.header.windowMaximized = IsZoomed(hwnd_) != FALSE;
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
        c.algorithmText = algoMode_ == AlgoMode::JavaScript
                              ? SortScriptLabel()
                              : GetAlgoInfo(static_cast<BuiltinAlgorithm>(
                                                std::clamp(builtinAlgo_, 0, kBuiltinCount - 1))).name;
        c.distributionText = DistributionName(cfg_.distribution);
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
        } else if (state_ == PlayState::Error && algoMode_ == AlgoMode::JavaScript) {
            c.opText = L"自定义排序脚本执行失败 · 请查看右侧“JS 排序”面板并修复脚本";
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
        d.distributionIndex = static_cast<int>(cfg_.distribution);
        d.sizeSliderActive = sliderDrag_ == SliderDrag::Size;
        d.editingField = fieldEditor_.EditingField();
        d.editBuffer = fieldEditor_.IsEditing() ? fieldEditor_.Buffer() : std::wstring();
        d.editSelectAll = fieldEditor_.SelectAll();
    }

    {
        ui::ScriptModel& s = model.script;
        s.activeTab = activeTab_;
        s.algorithmIndex = builtinAlgo_;
        s.sortPresetIndex = jsPreset_;
        s.sortPresetCustomText = jsPreset_ < 0 ? SortScriptLabel() : std::wstring();
        s.genPresetIndex = genPreset_;
        s.genPresetCustomText = genPreset_ < 0 ? GeneratorScriptLabel() : std::wstring();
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

    model.volume.visible = volume_.PopupOpen() && !openDropdown_ && audio_.Available();
    model.volume.volume = audio_.Volume();
    model.volume.dragging = volume_.Dragging();

    model.debug.visible = debugPopupVisible_;
    model.debug.lines = &debugLines_;
    model.debug.scrollLines = debugScrollLines_;
    model.debug.followTail = debugFollowTail_;

    // Hover tooltip is shown only while no animation (playback / verification)
    // is running: values/highlights change every frame and hiding it keeps the
    // retained-backbuffer fast animation path available regardless of pointer position.
    if (mouseInside_ && state_ != PlayState::Playing && !verifying_ && chartHover_ >= 0 &&
        !openDropdown_ && chartHover_ < static_cast<int>(currentData_.size())) {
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
        openDropdown_ != nullptr,
        IsJsTabActive() ? static_cast<const void*>(&ActiveEditor()) : nullptr,
        caretBlinkVisible_,
        logicalW_,
        logicalH_,
        dpiScale_,
        liveResizing_,
        &layout_,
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
        !openDropdown_ &&
        (!fieldEditor_.IsEditing() || fieldEditor_.EditingField() == FieldSpeed) && !liveResizing_ &&
        !model.tooltip.visible;

    if (fastPlaybackFrame) {
        // A hover transition of the volume popover only needs the tiny overlay
        // region updated; keep the current animation frame untouched. Scheduled
        // animation frames always repaint the dynamic panels as usual.
        const bool panelsNeeded = animationFrame || !volume_.OverlayOnlyRedrawPending();
        volume_.ClearOverlayOnlyRedraw();
        if (panelsNeeded) {
            statsPanel_.Render(ctx);
            chartPanel_.SetBounds(layout_.chart);
            chartPanel_.Update(ctx);
            chartPanel_.Render(ctx);
            playbackPanel_.SetBounds(layout_.playback);
            playbackPanel_.Update(ctx);
            playbackPanel_.Render(ctx);
        }
        if (scriptRedrawPending_) {
            // Text selection drag in the script editor during playback: the
            // rest of the static shell stays valid in the backbuffer, so only
            // the sidebar card is repainted.
            scriptPanel_.SetBounds(layout_.sidebarB);
            scriptPanel_.Update(ctx);
            scriptPanel_.Render(ctx);
            scriptRedrawPending_ = false;
        }
        volume_.UpdateOverlay(g, ctx);
        if (debugPopupVisible_) {
            debugPopup_.SetBounds(layout_.debugPopup);
            debugPopup_.Update(ctx);
            debugPopup_.Render(ctx);
        }
        return;
    }

    volume_.ClearOverlayOnlyRedraw();
    fullRedrawPending_ = false;
    scriptRedrawPending_ = false;
    backgroundPanel_.Render(ctx);
    titleBarPanel_.Update(ctx);
    titleBarPanel_.Render(ctx);
    headerPanel_.Update(ctx);
    headerPanel_.Render(ctx);
    statsPanel_.Render(ctx);

    chartPanel_.SetBounds(layout_.chart);
    chartPanel_.Update(ctx);
    chartPanel_.Render(ctx);

    playbackPanel_.SetBounds(layout_.playback);
    playbackPanel_.Update(ctx);
    playbackPanel_.Render(ctx);

    dataPanel_.SetBounds(layout_.sidebarA);
    dataPanel_.Update(ctx);
    dataPanel_.Render(ctx);

    scriptPanel_.SetBounds(layout_.sidebarB);
    scriptPanel_.Update(ctx);
    scriptPanel_.Render(ctx);

    if (model.tooltip.visible) tooltip_.Render(ctx);
    // Snapshot the freshly painted static scene beneath the volume popover so
    // later playback frames can update/restore it without a full redraw.
    volume_.InvalidateOverlay();
    volume_.UpdateOverlay(g, ctx);
    // Open dropdown lists belong to their DropdownWidget; drawn in the overlay
    // pass above every panel so they are never clipped by a panel boundary.
    if (openDropdown_) openDropdown_->RenderPopup(ctx);
    if (debugPopupVisible_) {
        debugPopup_.SetBounds(layout_.debugPopup);
        debugPopup_.Update(ctx);
        debugPopup_.Render(ctx);
    }
}

}  // namespace vs
