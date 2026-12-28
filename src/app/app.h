#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "app/app_layout.h"
#include "app/field_editor.h"
#include "app/volume_control.h"
#include "audio/audio_engine.h"
#include "data/data_generator.h"
#include "javascript/js_generator.h"
#include "javascript/js_presets.h"
#include "javascript/js_sort.h"
#include "sorting/algo_info.h"
#include "sorting/sort_engine.h"
#include "sorting/sort_types.h"
#include "ui/core/chart_metrics.h"
#include "ui/core/gdi_utils.h"
#include "ui/core/numeric_ranges.h"
#include "ui/core/theme.h"
#include "ui/core/ui_context.h"
#include "ui/core/ui_layout.h"
#include "ui/editor/code_editor.h"
#include "ui/overlays/debug_popup.h"
#include "ui/overlays/tooltip.h"
#include "ui/panels/background_panel.h"
#include "ui/panels/chart_panel.h"
#include "ui/panels/data_panel.h"
#include "ui/panels/header_panel.h"
#include "ui/panels/playback_panel.h"
#include "ui/panels/script_panel.h"
#include "ui/panels/stats_panel.h"

namespace vs {

// Application controller: owns data, playback state, input handling and hit
// testing. All drawing is delegated to the UI component hierarchy in src/ui.
class App {
public:
    // Result of one frame-loop pump:
    //   Idle   - nothing animating, wait for messages
    //   Active - animation running, next frame not due yet
    //   Paint  - a frame was invalidated and should be painted synchronously
    enum class AnimPumpResult { Idle, Active, Paint };

    static constexpr int kTimerBlink = 2;
    static constexpr int kTimerExternalEdit = 3;

    explicit App(HWND hwnd);
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    HWND Window() const { return hwnd_; }
    float DpiScale() const { return dpiScale_; }
    // True while the pointer is inside an interactive part of the custom title
    // bar row: header controls (caption buttons, sound toggle) or an open volume
    // popover (button, connector corridor and popup body) so hover and slider
    // dragging keep receiving client mouse input.
    bool IsTitleBarClientArea(float x, float y) const;

    void OnResize(int physicalWidth, int physicalHeight, float dpiScale);
    void Render(Gdiplus::Graphics& g);
    void OnMouseMove(float x, float y);
    void OnMouseLeave();
    void OnLButtonDown(float x, float y);
    void OnLButtonDoubleClick(float x, float y);
    void OnLButtonUp(float x, float y);
    void OnMouseWheel(float x, float y, int delta, bool shift);
    void OnKeyDown(WPARAM key);
    void OnChar(wchar_t ch);
    void OnTimer(int timerId);
    void OnKillFocus();
    void OnSetFocus();
    void OnEnterSizeMove();
    void OnExitSizeMove();
    void OnFilesDropped(const std::vector<std::wstring>& paths);
    HCURSOR CursorAt(float x, float y) const;
    // Advances playback/eased animation from the main message loop and returns
    // whether a frame should be painted now.
    AnimPumpResult PumpAnimation();

private:
    // UI-layer enums and editor type used throughout the controller.
    using PlayState = ui::PlayState;
    using AlgoMode = ui::AlgoMode;
    using BarCornerStyle = ui::BarCornerStyle;
    using SideTab = ui::SideTab;
    using SliderDrag = ui::SliderDrag;
    using CodeEditor = ui::CodeEditor;
    enum FieldIndex {
        FieldMin = ui::FieldMin,
        FieldMax = ui::FieldMax,
        FieldL = ui::FieldL,
        FieldR = ui::FieldR,
        FieldSize = ui::FieldSize,
        FieldSpeed = ui::FieldSpeed,
        FieldMaxSteps = ui::FieldMaxSteps,
        FieldTimeout = ui::FieldTimeout,
        FieldCount = ui::FieldCount
    };

    // ---- Layout / hit testing --------------------------------------------
    void UpdateLayout();
    ui::ChartGeometry GetChartGeom() const;
    void SyncFieldTexts();
    void ClampRangesToSize();
    std::wstring SortScriptLabel() const;
    std::wstring GeneratorScriptLabel() const;
    ui::ButtonWidget* HitButton(float x, float y) const;
    void PressButton(ui::ButtonWidget* button);
    void ClearPressedButton();
    float ChartMaxValue() const;

    // ---- Actions ----------------------------------------------------------
    void RegisterActions();
    void BindWidgetCallbacks();
    void HandleStartPause();
    void HandleStep();
    void HandleSkipToEnd();
    void HandleReset();
    void SetSideTab(SideTab tab);
    void ActivateSideTab(SideTab tab);
    void MarkAlgorithmChanged();
    bool IsJsTabActive() const { return activeTab_ == SideTab::JsSort || activeTab_ == SideTab::JsGenerator; }
    SideTab SortAlgoTab() const { return algoMode_ == AlgoMode::Builtin ? SideTab::Builtin : SideTab::JsSort; }
    CodeEditor& SortEditor() { return scriptPanel_.SortEditor(); }
    CodeEditor& GeneratorEditor() { return scriptPanel_.GeneratorEditor(); }
    CodeEditor& ActiveEditor();
    const CodeEditor& ActiveEditor() const;
    bool IsGeneratorErrorActive() const;
    bool IsAnimationRunning() const { return state_ == PlayState::Playing || verifying_; }
    void RegenerateCurrent();
    bool GenerateDataFromConfig();
    void CommitFieldEdit();
    void CancelFieldEdit();
    void BeginFieldEdit(int fieldIndex);
    void UpdateSizeFromX(float x);
    void UpdateSpeedFromX(float x);
    void ApplySizeValue(int newSize);
    void ApplySpeedValue(int newSpeed);
    void OpenDropdown(ui::DropdownWidget& dropdown);
    void ClosePopup();
    void ApplyDistributionChoice(int index);
    void ApplyAlgorithmChoice(int index);
    void ApplySortPresetChoice(int index);
    void ApplyGeneratorPresetChoice(int index);

    // External script files / generator data files
    void HandleImportDialog();
    void HandleExportDialog();
    void HandleExternalEdit();
    void PollExternalEdits();
    void ApplyExternalScriptText(bool generator, const std::wstring& text);
    void LoadSortScript(const std::wstring& text);
    void LoadGeneratorScript(const std::wstring& text);
    void CancelExternalEdit(bool generator);
    void ClearImportedScriptWatch(bool generator);
    void PollImportedScripts();
    void UpdateExternalEditTimer();
    void ImportScriptFile(const std::wstring& path);
    void ExportScriptFile(const std::wstring& path);

    // ---- Playback ---------------------------------------------------------
    bool PrepareSteps();
    void RewindPlayback(bool keepSteps);
    void ApplyStepForPlayback(const Step& step, std::chrono::steady_clock::time_point now);
    void TriggerStepAudio(const Step& step);
    void FinishPlayback();
    void StartVerification();
    bool AdvanceVerification(std::chrono::steady_clock::time_point now);
    void FinishVerification();
    float AnimProgressAt(std::chrono::steady_clock::time_point now) const;
    float AnimDurationForSpeed() const;

    // ---- Editor focus / blinking -----------------------------------------
    void StartBlinkTimer();
    void StopBlinkTimer();
    void UnfocusEditor();
    void FocusEditor();
    void NotifySortScriptEdited();
    void NotifyGeneratorScriptEdited();

    // Debug.Print / Debug.Println / script-error output popup.
    void AppendDebugOutput(const std::string& utf8);
    void AppendDebugError(const std::wstring& text);
    void AppendDebugText(const std::wstring& text, bool error);
    int DebugTotalLineCount() const;
    int DebugVisibleLineCount() const;

    void Redraw();

    // ---- State ------------------------------------------------------------
    HWND hwnd_ = nullptr;
    Fonts fonts_;
    float dpiScale_ = 1.0f;
    float logicalW_ = 1440.0f;
    float logicalH_ = 900.0f;

    // Data / configuration
    std::mt19937 rng_;
    DataConfig cfg_;
    std::vector<int> initialData_;
    int rangeL_ = 0;
    int rangeR_ = 47;

    // Sorting algorithm / chart appearance
    AlgoMode algoMode_ = AlgoMode::Builtin;
    int builtinAlgo_ = static_cast<int>(BuiltinAlgorithm::Quick);
    BarCornerStyle barCornerStyle_ = BarCornerStyle::Rounded;

    // Sidebar tabs / editors
    SideTab activeTab_ = SideTab::Builtin;
    int jsPreset_ = 0;   // -1 = script loaded from an external file
    int genPreset_ = 0;  // -1 = generator loaded from an external file
    std::wstring sortScriptDisplayName_;
    std::wstring genScriptDisplayName_;
    std::wstring generatorBaseDir_;  // directory of an imported generator; empty = working directory
    std::wstring generatorError_;    // non-empty => custom generator failed; old data is kept
    std::wstring fileIoError_;       // import / export failure message
    bool caretBlinkVisible_ = true;
    bool blinkTimerOn_ = false;

    // External editor sessions: slot 0 = JS sort, slot 1 = JS generator.
    bool externalEditActive_[2] = {false, false};
    std::wstring externalEditPath_[2];
    std::string externalEditLastUtf8_[2];
    // Imported external script files monitored for on-disk changes: same slots.
    std::wstring importedScriptPath_[2];
    std::string importedScriptLastUtf8_[2];
    bool externalEditTimerOn_ = false;

    // Playback
    PlayState state_ = PlayState::Idle;
    std::vector<Step> steps_;
    bool stepsReady_ = false;
    // Set when the selected algorithm/script changes while a run is active or
    // completed: the current run keeps playing unchanged, and the next fresh
    // run rebuilds its steps with the new selection.
    bool algorithmChangePending_ = false;
    std::size_t stepIndex_ = 0;
    std::vector<int> currentData_;
    std::vector<float> animFrom_;
    std::vector<float> animTo_;
    std::vector<unsigned char> verifyMarks_;
    SortStats stats_;
    bool hasActiveStep_ = false;
    Step activeStep_;
    std::wstring activeOpText_;
    std::wstring statusDetail_;
    std::wstring errorMessage_;
    bool finalSorted_ = false;
    int scriptMaxSteps_ = static_cast<int>(kDefaultMaxSteps);
    int scriptTimeoutMs_ = kJsTimeoutMs;
    bool debugPauseEnabled_ = false;
    double speedSps_ = std::min(90.0, static_cast<double>(ui::numeric::kMaxSpeed));
    double stepAccum_ = 0.0;
    std::chrono::steady_clock::time_point lastTick_{};
    std::chrono::steady_clock::time_point lastPaintRequest_{};
    std::chrono::steady_clock::time_point animStart_{};
    float animDuration_ = 0.1f;

    // Post-sort program verification sweep (low index -> high index).
    bool verifying_ = false;
    int verifyFirst_ = 0;
    int verifyCount_ = 0;
    int verifyVisited_ = 0;
    int verifyWrongCount_ = 0;
    float verifyDuration_ = 0.5f;
    std::chrono::steady_clock::time_point verifyStart_{};
    std::vector<unsigned char> verifyWrongMarks_;

    // Interaction
    float mouseX_ = -1.0f;
    float mouseY_ = -1.0f;
    bool mouseInside_ = false;
    int chartHover_ = -1;
    SliderDrag sliderDrag_ = SliderDrag::None;
    ui::ButtonWidget* pressedButton_ = nullptr;
    ui::DropdownWidget* openDropdown_ = nullptr;
    bool liveResizing_ = false;
    // Retained-backbuffer optimisation: playback frames only need to repaint
    // stats/chart/playback. Any user input, resize, caret blink or focus change
    // requests a full repaint of the static shell (background/header/sidebar).
    bool fullRedrawPending_ = true;
    bool animationFramePending_ = false;
    // Set while dragging a selection in the code editor during playback: the
    // next fast playback frame repaints only the script panel.
    bool scriptRedrawPending_ = false;

    // Debug output popup state.
    bool debugPopupVisible_ = false;
    std::vector<ui::DebugLine> debugLines_;
    std::wstring lastDebugError_;  // suppresses repeated identical failures
    int debugScrollLines_ = 0;
    bool debugFollowTail_ = true;

    // Services / composed controllers
    AudioEngine audio_;
    AppLayout layout_;
    FieldEditor fieldEditor_;
    VolumeControl volume_;

    // UI component tree (all rendering is delegated to these components).
    ui::BackgroundPanel backgroundPanel_;
    ui::HeaderPanel headerPanel_;
    ui::StatsPanel statsPanel_;
    ui::ChartPanel chartPanel_;
    ui::PlaybackPanel playbackPanel_;
    ui::DataPanel dataPanel_;
    ui::ScriptPanel scriptPanel_;
    ui::Tooltip tooltip_;
    ui::DebugPopup debugPopup_;
};

}  // namespace vs
