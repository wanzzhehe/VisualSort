#include "app/app.h"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "common/text_util.h"

namespace vs {

using namespace Gdiplus;

App::App(HWND hwnd) : hwnd_(hwnd) {
    // 1 ms timer resolution lets the frame loop wake on time and keeps painted
    // frames evenly spaced at ~60 fps.
    timeBeginPeriod(1);
    // Interactive animation is latency-sensitive: keep the UI thread above
    // ordinary background applications and opt out of Windows power throttling
    // (which may otherwise slow frames when the window is not foreground).
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    PROCESS_POWER_THROTTLING_STATE throttling{};
    throttling.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    throttling.StateMask = 0;
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &throttling, sizeof(throttling));
    std::random_device rd;
    const unsigned seed = rd() ^ static_cast<unsigned>(GetTickCount64()) ^
                          static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(hwnd));
    rng_.seed(seed);

    cfg_ = DataConfig{};
    rangeL_ = 0;
    rangeR_ = cfg_.size - 1;

    scriptPanel_.SortEditor().SetText(Utf8ToWide(GetJsSortPreset(jsPreset_).code));
    scriptPanel_.GeneratorEditor().SetText(Utf8ToWide(GetJsGeneratorPreset(genPreset_).code));

    audio_.Start();

    initialData_ = GenerateData(cfg_, rng_);
    currentData_ = initialData_;
    verifyMarks_.assign(initialData_.size(), 0);
    animFrom_.assign(initialData_.size(), 0.0f);
    animTo_.assign(initialData_.size(), 0.0f);
    for (std::size_t i = 0; i < initialData_.size(); ++i) {
        animFrom_[i] = animTo_[i] = static_cast<float>(initialData_[i]);
    }

    RegisterActions();
    SyncFieldTexts();
    UpdateLayout();
}

App::~App() {
    if (externalEditTimerOn_ && hwnd_) {
        KillTimer(hwnd_, kTimerExternalEdit);
        externalEditTimerOn_ = false;
    }
    for (int slot = 0; slot < 2; ++slot) {
        externalEditActive_[slot] = false;
        importedScriptPath_[slot].clear();
        importedScriptLastUtf8_[slot].clear();
        if (!externalEditPath_[slot].empty()) {
            DeleteFileW(externalEditPath_[slot].c_str());
            externalEditPath_[slot].clear();
        }
    }
    audio_.Shutdown();
    timeEndPeriod(1);
}

void App::Redraw() {
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

namespace {

constexpr std::size_t kMaxDebugChars = 200000;

void TrimDebugLines(std::vector<ui::DebugLine>& lines) {
    std::size_t total = 0;
    for (const ui::DebugLine& line : lines) total += line.text.size() + 1;
    while (lines.size() > 1 && total > kMaxDebugChars) {
        total -= lines.front().text.size() + 1;
        lines.erase(lines.begin());
    }
}

}  // namespace

void App::AppendDebugText(const std::wstring& text, bool error) {
    if (text.empty()) return;
    if (debugLines_.empty()) debugLines_.emplace_back();
    if (error) {
        // Error output always starts on its own line and is terminated by a
        // fresh normal line so later Debug.Print output is not highlighted.
        if (!debugLines_.back().text.empty()) debugLines_.emplace_back();
        debugLines_.back().error = true;
        for (wchar_t ch : text) {
            if (ch == L'\r') continue;
            if (ch == L'\n') {
                debugLines_.push_back(ui::DebugLine{L"", true});
                continue;
            }
            debugLines_.back().text.push_back(ch);
        }
        if (debugLines_.back().text.empty()) {
            debugLines_.back().error = false;
        } else {
            debugLines_.emplace_back();
        }
    } else {
        for (wchar_t ch : text) {
            if (ch == L'\r') continue;
            if (ch == L'\n') {
                debugLines_.emplace_back();
                continue;
            }
            debugLines_.back().text.push_back(ch);
        }
    }
    TrimDebugLines(debugLines_);
}

void App::AppendDebugOutput(const std::string& utf8) {
    const std::wstring text = Utf8ToWide(utf8);
    if (text.empty()) return;
    // New output in between: an identical error later should appear again.
    lastDebugError_.clear();
    AppendDebugText(text, false);
    debugFollowTail_ = true;
    debugScrollLines_ = 0;
    if (debugPopupVisible_) {
        fullRedrawPending_ = true;
        Redraw();
    }
}

void App::AppendDebugError(const std::wstring& text) {
    if (text.empty()) return;
    // Repeated identical failures (e.g. live generator editing) are shown once
    // until other output or a different error arrives.
    if (text == lastDebugError_) return;
    lastDebugError_ = text;
    AppendDebugText(text, true);
    debugFollowTail_ = true;
    debugScrollLines_ = 0;
    if (debugPopupVisible_) {
        fullRedrawPending_ = true;
        Redraw();
    }
}

int App::DebugTotalLineCount() const {
    return debugLines_.empty() ? 1 : static_cast<int>(debugLines_.size());
}

int App::DebugVisibleLineCount() const {
    // Mirrors DebugPopup::Render using the popup's shared layout metrics.
    using Popup = ui::DebugPopup;
    const float textHeight = std::max(Popup::kLineHeight,
                                      layout_.debugPopup.Height - Popup::kContentTop - Popup::kBottomPad -
                                          2.0f * Popup::kTextInset);
    return std::max(1, static_cast<int>(std::floor(textHeight / Popup::kLineHeight)));
}

App::CodeEditor& App::ActiveEditor() {
    return activeTab_ == SideTab::JsGenerator ? scriptPanel_.GeneratorEditor() : scriptPanel_.SortEditor();
}

const App::CodeEditor& App::ActiveEditor() const {
    return activeTab_ == SideTab::JsGenerator ? scriptPanel_.GeneratorEditor() : scriptPanel_.SortEditor();
}

bool App::IsGeneratorErrorActive() const {
    return cfg_.distribution == Distribution::CustomJavaScript && !generatorError_.empty();
}

}  // namespace vs