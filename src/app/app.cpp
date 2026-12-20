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

    sortEditor_.SetText(Utf8ToWide(GetJsSortPreset(jsPreset_).code));
    genEditor_.SetText(Utf8ToWide(GetJsGeneratorPreset(genPreset_).code));
    HDC screen = GetDC(hwnd_);
    if (screen) {
        Graphics measure(screen);
        const float charWidth = MeasureTextWidth(measure, L"0000000000", fonts_.code) / 10.0f;
        sortEditor_.SetCharWidth(charWidth > 4.0f ? charWidth : 7.2f);
        genEditor_.SetCharWidth(charWidth > 4.0f ? charWidth : 7.2f);
        ReleaseDC(hwnd_, screen);
    }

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

void App::AppendDebugOutput(const std::string& utf8) {
    if (utf8.empty()) return;
    debugText_ += Utf8ToWide(utf8);
    constexpr std::size_t kMaxDebugChars = 200000;
    if (debugText_.size() > kMaxDebugChars) {
        debugText_.erase(0, debugText_.size() - kMaxDebugChars);
    }
    debugFollowTail_ = true;
    debugScrollLines_ = 0;
    if (debugPopupVisible_) {
        fullRedrawPending_ = true;
        Redraw();
    }
}

int App::DebugTotalLineCount() const {
    int lines = 1;
    for (wchar_t ch : debugText_) {
        if (ch == L'\n') ++lines;
    }
    return lines;
}

int App::DebugVisibleLineCount() const {
    // Matches DebugPopup::Render: content top 56 + bottom padding 16 + inner 8*2,
    // with 17 logical pixels per line.
    const float textHeight = std::max(17.0f, layout_.debugPopup.Height - 56.0f - 16.0f - 16.0f);
    return std::max(1, static_cast<int>(std::floor(textHeight / 17.0f)));
}

App::CodeEditor& App::ActiveEditor() {
    return activeTab_ == SideTab::JsGenerator ? genEditor_ : sortEditor_;
}

const App::CodeEditor& App::ActiveEditor() const {
    return activeTab_ == SideTab::JsGenerator ? genEditor_ : sortEditor_;
}

bool App::IsGeneratorErrorActive() const {
    return cfg_.distribution == Distribution::CustomJavaScript && !generatorError_.empty();
}

}  // namespace vs