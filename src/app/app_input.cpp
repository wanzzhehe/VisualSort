#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/core/chart_metrics.h"

namespace vs {

using namespace Gdiplus;

void App::StartBlinkTimer() {
    caretBlinkVisible_ = true;
    if (blinkTimerOn_) KillTimer(hwnd_, kTimerBlink);
    SetTimer(hwnd_, kTimerBlink, 540, nullptr);
    blinkTimerOn_ = true;
}

void App::StopBlinkTimer() {
    if (blinkTimerOn_) {
        KillTimer(hwnd_, kTimerBlink);
        blinkTimerOn_ = false;
    }
    caretBlinkVisible_ = true;
}

void App::FocusEditor() {
    if (fieldEditor_.IsEditing()) CommitFieldEdit();
    if (!IsJsTabActive()) return;
    ActiveEditor().SetFocused(true);
    StartBlinkTimer();
}

void App::UnfocusEditor() {
    bool wasFocused = false;
    if (sortEditor_.Focused()) {
        sortEditor_.SetFocused(false);
        wasFocused = true;
    }
    if (genEditor_.Focused()) {
        genEditor_.SetFocused(false);
        wasFocused = true;
    }
    if (wasFocused) StopBlinkTimer();
}

void App::NotifySortScriptEdited() {
    if (activeTab_ != SideTab::JsSort) return;
    CancelExternalEdit(false);
    ClearImportedScriptWatch(false);
    // Once manually edited, the script is no longer an unmodified preset or file.
    jsPreset_ = -1;
    sortScriptDisplayName_.clear();
    // Editing the sorting script invalidates any prepared steps or previous error
    // without interrupting an in-flight animation.
    sortEditor_.ClearErrorLine();
    fileIoError_.clear();
    MarkAlgorithmChanged();
    StartBlinkTimer();
    Redraw();
}

void App::NotifyGeneratorScriptEdited() {
    if (activeTab_ != SideTab::JsGenerator) return;
    CancelExternalEdit(true);
    ClearImportedScriptWatch(true);
    // Keep generatorBaseDir_ (relative readFile() base) but drop the preset/file label.
    genPreset_ = -1;
    genScriptDisplayName_.clear();
    fileIoError_.clear();
    if (cfg_.distribution == Distribution::CustomJavaScript) {
        // Live feedback: re-run the generator on every edit. On failure the
        // previous valid data is kept and the error is shown below the editor.
        RegenerateCurrent();
    } else {
        StartBlinkTimer();
        Redraw();
    }
}

void App::PressButton(ui::ButtonWidget* button) {
    if (pressedButton_ == button) return;
    ClearPressedButton();
    if (!button) return;
    if (button->Press()) {
        pressedButton_ = button;
    }
}

void App::ClearPressedButton() {
    if (!pressedButton_) return;
    pressedButton_->Release(false);
    pressedButton_ = nullptr;
}

void App::OnKillFocus() {
    fullRedrawPending_ = true;
    if (fieldEditor_.IsEditing()) CommitFieldEdit();
    if (openDropdown_ != DropdownId::None) ClosePopup();
    if (blinkTimerOn_) {
        KillTimer(hwnd_, kTimerBlink);
        blinkTimerOn_ = false;
    }
    caretBlinkVisible_ = true;
    ClearPressedButton();
    if (volume_.Dragging()) {
        volume_.SetDragging(false);
        ReleaseCapture();
    }
    volume_.SetPopupOpen(false);
    if (sliderDrag_ != SliderDrag::None) {
        sliderDrag_ = SliderDrag::None;
        ReleaseCapture();
    }
    bool wasDragging = false;
    if (sortEditor_.IsDragging()) {
        sortEditor_.MouseUp();
        wasDragging = true;
    }
    if (genEditor_.IsDragging()) {
        genEditor_.MouseUp();
        wasDragging = true;
    }
    if (wasDragging) ReleaseCapture();
    Redraw();
}

void App::OnSetFocus() {
    fullRedrawPending_ = true;
    if (externalEditTimerOn_) PollExternalEdits();
    if (IsJsTabActive() && ActiveEditor().Focused()) StartBlinkTimer();
}

void App::OnEnterSizeMove() {
    fullRedrawPending_ = true;
    liveResizing_ = true;
}

void App::OnExitSizeMove() {
    if (!liveResizing_) return;
    fullRedrawPending_ = true;
    liveResizing_ = false;
    Redraw();  // rebuild the cached background at the final size
}

void App::OnTimer(int timerId) {
    if (timerId == kTimerBlink) {
        fullRedrawPending_ = true;
        caretBlinkVisible_ = !caretBlinkVisible_;
        Redraw();
    } else if (timerId == kTimerExternalEdit) {
        PollExternalEdits();
    }
}

// ---------------------------------------------------------------------------
// Mouse input
// ---------------------------------------------------------------------------

void App::OnMouseMove(float x, float y) {
    // While sorting is playing smoothly, pointer motion alone must not force a
    // full shell redraw: the fast playback frame already repaints the dynamic
    // panels (chart / playback controls), and a full redraw costs ~15-20 ms at
    // N = 200, which would drop a frame on every mouse move. Hover feedback in
    // the static sidebar simply catches up on the next full redraw instead.
    const bool smoothPlayback = IsAnimationRunning();
    if (!smoothPlayback) fullRedrawPending_ = true;
    mouseX_ = x;
    mouseY_ = y;
    mouseInside_ = true;

    if (openDropdown_ != DropdownId::None) {
        fullRedrawPending_ = true;
        volume_.SetPopupOpen(false);
        const int hover = PopupItemAt(x, y);
        if (hover != popupHover_) {
            popupHover_ = hover;
            Redraw();
        }
        return;
    }

    if (volume_.Dragging()) {
        if (smoothPlayback) {
            volume_.RequestOverlayOnlyRedraw();
        } else {
            fullRedrawPending_ = true;
        }
        volume_.SetVolumeFromX(x, audio_);
        Redraw();
        return;
    }

    if (sliderDrag_ == SliderDrag::Size) {
        fullRedrawPending_ = true;
        volume_.SetPopupOpen(false);
        UpdateSizeFromX(x);
        return;
    }
    if (sliderDrag_ == SliderDrag::Speed) {
        volume_.SetPopupOpen(false);
        UpdateSpeedFromX(x);
        return;
    }
    if (IsJsTabActive() && ActiveEditor().IsDragging()) {
        fullRedrawPending_ = true;
        volume_.SetPopupOpen(false);
        ActiveEditor().MouseMove(x, y);
        StartBlinkTimer();
        Redraw();
        return;
    }

    // Volume popover stays open while the pointer is over the sound toggle or
    // within the popover / its connector corridor.
    if (volume_.UpdateHover(x, y, audio_.Available())) {
        // While playing, the popover is a small retained overlay on the
        // backbuffer; only update that region instead of redrawing the shell.
        chartHover_ = -1;
        if (smoothPlayback) {
            volume_.RequestOverlayOnlyRedraw();
        } else {
            fullRedrawPending_ = true;
        }
        Redraw();
        return;
    }
    int hover = -1;
    const ChartGeom geom = GetChartGeom();
    const int dataCount = static_cast<int>(currentData_.size());
    if (dataCount > 0 && y >= geom.laneTop && y <= geom.barsBottom + 26.0f) {
        // Hover mapping follows the exact same bar/gap layout as the chart.
        const ui::ChartBarLayout barLayout =
            ui::ComputeChartBarLayout(geom.plotLeft, geom.plotRight, dataCount, dpiScale_);
        const int idx = barLayout.IndexAtLogicalX(x);
        if (idx >= 0 && idx < dataCount) hover = idx;
    }
    chartHover_ = hover;
    if (smoothPlayback) {
        return;  // the next scheduled playback frame repaints the dynamic panels
    }
    // Redraw on every move so hover / pressed feedback always tracks the pointer.
    Redraw();
}

void App::OnMouseLeave() {
    const bool smoothPlayback = IsAnimationRunning();
    const bool hadVolumePopup = volume_.CloseOnLeave();
    if (!smoothPlayback) fullRedrawPending_ = true;
    mouseInside_ = false;
    mouseX_ = -1.0f;
    mouseY_ = -1.0f;
    chartHover_ = -1;
    if (hadVolumePopup && smoothPlayback) {
        volume_.RequestOverlayOnlyRedraw();
        Redraw();
    } else if (!smoothPlayback) {
        Redraw();
    }
}

void App::OnLButtonDown(float x, float y) {
    fullRedrawPending_ = true;
    mouseX_ = x;
    mouseY_ = y;
    mouseInside_ = true;

    if (debugPopupVisible_ && layout_.debugPopup.Contains(x, y)) {
        PressButton(debugPopup_.HitButton(x, y));
        if (pressedButton_) SetCapture(hwnd_);
        Redraw();
        return;
    }

    if (openDropdown_ != DropdownId::None) {
        const DropdownId id = openDropdown_;
        const int index = PopupItemAt(x, y);
        openDropdown_ = DropdownId::None;
        popupHover_ = -1;
        if (index >= 0) {
            ApplyDropdown(id, index);
        } else {
            Redraw();
        }
        return;
    }

    // Volume popover / slider sits above the controls underneath it.
    if (audio_.Available()) {
        const bool overSoundButton = volume_.HitButton(x, y);
        if (volume_.PopupOpen() || volume_.Dragging()) {
            if (volume_.HitSlider(x, y)) {
                const bool smoothVolumeDrag =
                    (state_ == PlayState::Playing && !fieldEditor_.IsEditing());
                UnfocusEditor();
                if (fieldEditor_.IsEditing()) CommitFieldEdit();
                if (smoothVolumeDrag) {
                    fullRedrawPending_ = false;
                    volume_.RequestOverlayOnlyRedraw();
                }
                volume_.SetDragging(true);
                SetCapture(hwnd_);
                volume_.SetVolumeFromX(x, audio_);
                Redraw();
                return;
            }
            if (volume_.HitPopup(x, y)) {
                return;  // consume clicks on the popover body
            }
        }
        if (!overSoundButton && !volume_.Dragging()) volume_.SetPopupOpen(false);
    }

    // Clicking outside the active numeric field commits it first (including when
    // jumping directly from one field to another).
    if (fieldEditor_.IsEditing()) {
        const bool insideSameField = layout_.fields[fieldEditor_.EditingField()].Contains(x, y);
        if (!insideSameField) CommitFieldEdit();
    }

    // Code editor (sorting script or data generator, depending on the active tab).
    if (IsJsTabActive() && layout_.editor.Contains(x, y)) {
        FocusEditor();
        ActiveEditor().MouseDown(x, y, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        SetCapture(hwnd_);
        StartBlinkTimer();
        Redraw();
        return;
    }

    // Any other control click moves keyboard focus away from the script editor.
    UnfocusEditor();

    // Numeric fields. Checked before sliders because the data-size field sits
    // above the size slider's generous hit area.
    for (int i = 0; i < FieldCount; ++i) {
        if (layout_.fields[i].Contains(x, y)) {
            BeginFieldEdit(i);
            return;
        }
    }

    // Sliders.
    if (layout_.HitSizeSlider(x, y)) {
        sliderDrag_ = SliderDrag::Size;
        SetCapture(hwnd_);
        UpdateSizeFromX(x);
        return;
    }
    if (layout_.HitSpeedSlider(x, y)) {
        sliderDrag_ = SliderDrag::Speed;
        SetCapture(hwnd_);
        UpdateSpeedFromX(x);
        return;
    }

    // Buttons and dropdown triggers (activated on release for proper pressed feedback).
    if (ui::ButtonWidget* button = HitButton(x, y)) {
        PressButton(button);
        if (pressedButton_) SetCapture(hwnd_);
        Redraw();
        return;
    }

    // Blank area.
    ClearPressedButton();
    Redraw();
}

void App::OnLButtonUp(float x, float y) {
    const bool smoothPlayback = IsAnimationRunning();
    fullRedrawPending_ = true;
    mouseX_ = x;
    mouseY_ = y;

    if (volume_.Dragging()) {
        volume_.SetDragging(false);
        ReleaseCapture();
        if (smoothPlayback) {
            fullRedrawPending_ = false;
            volume_.RequestOverlayOnlyRedraw();
        }
        Redraw();
        return;
    }
    if (sliderDrag_ != SliderDrag::None) {
        sliderDrag_ = SliderDrag::None;
        ReleaseCapture();
        return;
    }
    if (IsJsTabActive() && ActiveEditor().IsDragging()) {
        ActiveEditor().MouseUp();
        ReleaseCapture();
        return;
    }
    if (pressedButton_) {
        ui::ButtonWidget* pressed = pressedButton_;
        pressedButton_ = nullptr;
        // Release fires the widget's OnRelease / OnClick callbacks; the click
        // only counts when the pointer is still over the pressed button.
        pressed->Release(HitButton(x, y) == pressed);
        ReleaseCapture();
        Redraw();
    }
}

void App::OnMouseWheel(float x, float y, int delta, bool shift) {
    if (debugPopupVisible_ && layout_.debugPopup.Contains(x, y)) {
        const int maxScroll = std::max(0, DebugTotalLineCount() - DebugVisibleLineCount());
        const int current = debugFollowTail_ ? maxScroll : std::clamp(debugScrollLines_, 0, maxScroll);
        const int notches = std::max(1, std::abs(delta) / 120);
        const int step = (delta > 0 ? -3 : 3) * notches;
        const int next = std::clamp(current + step, 0, maxScroll);
        debugScrollLines_ = next;
        debugFollowTail_ = (next >= maxScroll);
        fullRedrawPending_ = true;
        Redraw();
        return;
    }
    if (openDropdown_ != DropdownId::None) {
        fullRedrawPending_ = true;
        return;
    }
    if (audio_.Available() && volume_.HitButtonOrPopup(x, y)) {
        volume_.AdjustVolumeByWheel(delta, audio_);
        if (state_ == PlayState::Playing) {
            volume_.RequestOverlayOnlyRedraw();
        } else {
            fullRedrawPending_ = true;
        }
        Redraw();
        return;
    }
    fullRedrawPending_ = true;
    if (IsJsTabActive() && layout_.editor.Contains(x, y)) {
        ActiveEditor().Wheel(delta, shift);
        Redraw();
    }
}

// ---------------------------------------------------------------------------
// Keyboard input
// ---------------------------------------------------------------------------

void App::OnKeyDown(WPARAM key) {
    fullRedrawPending_ = true;
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (openDropdown_ != DropdownId::None) {
        const int count = DropdownCount(openDropdown_);
        if (key == VK_ESCAPE) {
            ClosePopup();
        } else if (key == VK_UP) {
            popupHover_ = (popupHover_ <= 0 ? count - 1 : popupHover_ - 1);
            Redraw();
        } else if (key == VK_DOWN) {
            popupHover_ = (popupHover_ + 1) % std::max(1, count);
            Redraw();
        } else if (key == VK_RETURN || key == VK_SPACE) {
            const DropdownId id = openDropdown_;
            const int index = popupHover_;
            openDropdown_ = DropdownId::None;
            popupHover_ = -1;
            if (index >= 0 && index < count) ApplyDropdown(id, index);
        }
        return;
    }

    if (fieldEditor_.IsEditing()) {
        if (key == VK_RETURN) {
            CommitFieldEdit();
        } else if (key == VK_ESCAPE) {
            CancelFieldEdit();
        } else if (key == VK_BACK) {
            fieldEditor_.Backspace();
            Redraw();
        } else if (key == VK_TAB) {
            CommitFieldEdit();
        }
        return;
    }

    if (IsJsTabActive() && ActiveEditor().Focused()) {
        if (key == VK_ESCAPE) {
            UnfocusEditor();
            Redraw();
            return;
        }
        CodeEditor& editor = ActiveEditor();
        const std::wstring before = editor.Text();
        if (editor.KeyDown(key, ctrl, shift)) {
            if (editor.Text() != before) {
                if (activeTab_ == SideTab::JsGenerator) {
                    NotifyGeneratorScriptEdited();
                } else {
                    NotifySortScriptEdited();
                }
            } else {
                StartBlinkTimer();
                Redraw();
            }
        }
        return;
    }

    // Global shortcuts (inactive while typing in the script editor or a field).
    switch (key) {
        case VK_SPACE:
            playbackPanel_.StartButton().Click();
            break;
        case 'S':
            if (!ctrl) playbackPanel_.StepButton().Click();
            break;
        case 'F':
            if (!ctrl) playbackPanel_.SkipButton().Click();
            break;
        case 'R':
            if (!ctrl) playbackPanel_.ResetButton().Click();
            break;
        case VK_ESCAPE:
            UnfocusEditor();
            break;
        default:
            break;
    }
}

void App::OnChar(wchar_t ch) {
    fullRedrawPending_ = true;
    if (fieldEditor_.IsEditing()) {
        if (ch >= L'0' && ch <= L'9') {
            fieldEditor_.AppendDigit(ch);
            Redraw();
        }
        return;
    }
    if (IsJsTabActive() && ActiveEditor().Focused()) {
        if (GetKeyState(VK_CONTROL) & 0x8000) return;
        CodeEditor& editor = ActiveEditor();
        const std::wstring before = editor.Text();
        editor.CharInput(ch);
        if (editor.Text() != before) {
            if (activeTab_ == SideTab::JsGenerator) {
                NotifyGeneratorScriptEdited();
            } else {
                NotifySortScriptEdited();
            }
        } else {
            StartBlinkTimer();
            Redraw();
        }
    }
}

}  // namespace vs