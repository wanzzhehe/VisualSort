#include "app/app.h"
#include "app/app_helpers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace vs {

using namespace detail;

namespace {

std::wstring DescribeStepText(const Step& s, const std::vector<int>& data) {
    auto val = [&data](int idx) -> int {
        if (idx < 0 || idx >= static_cast<int>(data.size())) return 0;
        return data[static_cast<std::size_t>(idx)];
    };
    auto at = [](int idx) { return L"a[" + std::to_wstring(idx) + L"]"; };

    switch (s.type) {
        case StepType::Compare: {
            const int vi = val(s.i);
            const int vj = val(s.j);
            const wchar_t* rel = vi > vj ? L">" : (vi < vj ? L"<" : L"=");
            return L"比较 " + at(s.i) + L" = " + std::to_wstring(vi) + L" 与 " + at(s.j) + L" = " +
                   std::to_wstring(vj) + L"   →   " + std::to_wstring(vi) + L" " + rel + L" " +
                   std::to_wstring(vj);
        }
        case StepType::CompareValues: {
            const wchar_t* rel = s.value > s.value2 ? L">" : (s.value < s.value2 ? L"<" : L"=");
            return L"归并比较临时值 " + std::to_wstring(s.value) + L" 与 " + std::to_wstring(s.value2) +
                   L"   →   " + std::to_wstring(s.value) + L" " + rel + L" " + std::to_wstring(s.value2);
        }
        case StepType::CompareValue: {
            const int vi = val(s.i);
            std::wostringstream number;
            number << std::setprecision(10) << s.number;
            const std::wstring rhs = number.str();
            const wchar_t* rel = static_cast<double>(vi) > s.number
                                     ? L">"
                                     : (static_cast<double>(vi) < s.number ? L"<" : L"=");
            return L"比较 " + at(s.i) + L" = " + std::to_wstring(vi) + L" 与值 " + rhs + L"   →   " +
                   std::to_wstring(vi) + L" " + rel + L" " + rhs;
        }
        case StepType::Access:
            return L"访问 " + at(s.i) + L" = " + std::to_wstring(val(s.i));
        case StepType::Assign:
            return L"赋值 " + at(s.i) + L" ← " + std::to_wstring(s.value);
        case StepType::Swap:
            if (s.i == s.j) return L"交换 " + at(s.i) + L"（与自身交换）";
            return L"交换 " + at(s.i) + L" = " + std::to_wstring(val(s.i)) + L"  ↔  " + at(s.j) + L" = " +
                   std::to_wstring(val(s.j));
        case StepType::DebugPause:
            return L"调试暂停 · 点击“继续”或“单步”恢复播放";
    }
    return L"";
}

}  // namespace

void App::RewindPlayback(bool keepSteps) {
    audio_.ClearPending();
    state_ = PlayState::Idle;
    stepIndex_ = 0;
    stepAccum_ = 0.0;
    stats_.reset();
    currentData_ = initialData_;
    const std::size_t n = initialData_.size();
    verifyMarks_.assign(n, 0);
    animFrom_.resize(n);
    animTo_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        animFrom_[i] = animTo_[i] = static_cast<float>(initialData_[i]);
    }
    hasActiveStep_ = false;
    activeStep_ = Step{};
    activeOpText_.clear();
    statusDetail_.clear();
    errorMessage_.clear();
    finalSorted_ = false;
    algorithmChangePending_ = false;
    verifying_ = false;
    verifyFirst_ = 0;
    verifyCount_ = 0;
    verifyVisited_ = 0;
    verifyWrongCount_ = 0;
    verifyWrongMarks_.clear();
    if (!keepSteps) {
        steps_.clear();
        stepsReady_ = false;
    }
}

float App::AnimDurationForSpeed() const {
    const double interval = 1.0 / std::max(1.0, speedSps_);
    return static_cast<float>(std::clamp(interval * 0.9, 0.045, 0.22));
}

float App::AnimProgressAt(std::chrono::steady_clock::time_point now) const {
    if (state_ == PlayState::Idle || state_ == PlayState::Error) return 1.0f;
    const double elapsed = std::chrono::duration<double>(now - animStart_).count();
    if (animDuration_ <= 0.0f) return 1.0f;
    return Clamp01(static_cast<float>(elapsed / animDuration_));
}

bool App::PrepareSteps() {
    RunResult result;
    if (algoMode_ == AlgoMode::Builtin) {
        result = RunBuiltin(static_cast<BuiltinAlgorithm>(builtinAlgo_), initialData_, rangeL_, rangeR_,
                            kDefaultMaxSteps);
    } else {
        result = RunJavaScriptSort(WideToUtf8(SortEditor().Text()), initialData_, rangeL_, rangeR_,
                                   static_cast<std::size_t>(scriptMaxSteps_), scriptTimeoutMs_,
                                   debugPauseEnabled_);
    }
    AppendDebugOutput(result.debugOutput);

    if (!result.ok) {
        errorMessage_ = Utf8ToWide(result.error);
        steps_.clear();
        stepsReady_ = false;
        stepIndex_ = 0;
        stepAccum_ = 0.0;
        stats_.reset();
        currentData_ = initialData_;
        verifyMarks_.assign(initialData_.size(), 0);
        animFrom_.resize(initialData_.size());
        animTo_.resize(initialData_.size());
        for (std::size_t i = 0; i < initialData_.size(); ++i) {
            animFrom_[i] = animTo_[i] = static_cast<float>(initialData_[i]);
        }
        hasActiveStep_ = false;
        activeOpText_.clear();
        state_ = PlayState::Error;
        finalSorted_ = false;
        verifying_ = false;
        verifyWrongMarks_.clear();
        statusDetail_ = L"执行失败";
        if (algoMode_ == AlgoMode::JavaScript) {
            SortEditor().SetErrorLine(ParseErrorLineFromMessage(result.error));
        }
        return false;
    }

    steps_ = std::move(result.steps);
    stepsReady_ = true;
    errorMessage_.clear();
    SortEditor().ClearErrorLine();
    return true;
}

void App::ApplyStepForPlayback(const Step& step, std::chrono::steady_clock::time_point now) {
    // Start the new animation from whatever is currently visible on screen.
    const float eased = EaseOutCubic(AnimProgressAt(now));
    for (std::size_t i = 0; i < animFrom_.size(); ++i) {
        animFrom_[i] = animFrom_[i] + (animTo_[i] - animFrom_[i]) * eased;
    }

    ApplyStep(step, currentData_, stats_);
    activeStep_ = step;
    hasActiveStep_ = true;
    activeOpText_ = DescribeStepText(step, currentData_);

    for (std::size_t i = 0; i < animTo_.size(); ++i) {
        animTo_[i] = static_cast<float>(currentData_[i]);
    }
    animStart_ = now;
    animDuration_ = AnimDurationForSpeed();
    ++stepIndex_;
}

void App::TriggerStepAudio(const Step& step) {
    if (!audio_.Available() || !audio_.Enabled()) return;
    const int maxValue = std::max(1, static_cast<int>(std::lround(ChartMaxValue())));
    auto valueAt = [this](int idx) -> int {
        if (idx < 0 || idx >= static_cast<int>(currentData_.size())) return 0;
        return currentData_[static_cast<std::size_t>(idx)];
    };
    switch (step.type) {
        case StepType::Compare:
            audio_.PlayPair(valueAt(step.i), valueAt(step.j), maxValue, 48);
            break;
        case StepType::CompareValues:
            audio_.PlayPair(step.value, step.value2, maxValue, 48);
            break;
        case StepType::CompareValue: {
            const long long rounded = std::llround(step.number);
            const int rhs = static_cast<int>(std::clamp<long long>(rounded, 0, maxValue));
            audio_.PlayPair(valueAt(step.i), rhs, maxValue, 48);
            break;
        }
        case StepType::Access:
            audio_.PlayValue(valueAt(step.i), maxValue, 54);
            break;
        case StepType::Assign:
            audio_.PlayValue(step.value, maxValue, 54);
            break;
        case StepType::Swap:
            audio_.PlayPair(valueAt(step.i), valueAt(step.j), maxValue, 48);
            break;
        case StepType::DebugPause:
            break;
    }
}

void App::StartVerification() {
    const int n = static_cast<int>(currentData_.size());
    verifyFirst_ = std::max(0, rangeL_);
    const int last = std::min(rangeR_, n - 1);
    verifyCount_ = last >= verifyFirst_ ? last - verifyFirst_ + 1 : 0;
    verifyVisited_ = 0;
    verifyWrongCount_ = 0;
    verifyMarks_.assign(currentData_.size(), 0);
    verifyWrongMarks_ = FindMisplacedIndices(currentData_, initialData_, rangeL_, rangeR_);
    for (int i = verifyFirst_; i <= last; ++i) {
        if (verifyWrongMarks_[static_cast<std::size_t>(i)]) ++verifyWrongCount_;
    }
    finalSorted_ = false;
    verifying_ = verifyCount_ > 0;
    verifyDuration_ = std::clamp(0.4f + 0.0008f * static_cast<float>(verifyCount_), 0.45f, 1.2f);
    verifyStart_ = std::chrono::steady_clock::now();
    if (!verifying_) {
        FinishVerification();
        return;
    }
    statusDetail_ = L"排序完成 · 正在校验排序结果…";
}

bool App::AdvanceVerification(std::chrono::steady_clock::time_point now) {
    if (!verifying_) return false;
    const double elapsed = std::chrono::duration<double>(now - verifyStart_).count();
    const float progress = verifyDuration_ > 0.0f
                               ? std::clamp(static_cast<float>(elapsed / verifyDuration_), 0.0f, 1.0f)
                               : 1.0f;
    const int target = progress >= 1.0f
                           ? verifyCount_
                           : std::min(verifyCount_, static_cast<int>(std::floor(progress * verifyCount_)));
    int lastCheckedIndex = -1;
    while (verifyVisited_ < target) {
        const int index = verifyFirst_ + verifyVisited_;
        if (index >= 0 && index < static_cast<int>(verifyMarks_.size())) {
            verifyMarks_[static_cast<std::size_t>(index)] = 1;
            lastCheckedIndex = index;
        }
        ++verifyVisited_;
    }
    if (lastCheckedIndex >= 0 && audio_.Available() && audio_.Enabled()) {
        const int maxValue = std::max(1, static_cast<int>(std::lround(ChartMaxValue())));
        const int value = (lastCheckedIndex < static_cast<int>(currentData_.size()))
                              ? currentData_[static_cast<std::size_t>(lastCheckedIndex)]
                              : 0;
        audio_.PlayValue(value, maxValue, 48);
    }
    if (progress >= 1.0f) {
        FinishVerification();
        return false;
    }
    return true;
}

void App::FinishVerification() {
    verifying_ = false;
    for (int i = verifyFirst_; i < verifyFirst_ + verifyCount_ &&
                               i < static_cast<int>(verifyMarks_.size());
         ++i) {
        const bool wrong = i < static_cast<int>(verifyWrongMarks_.size()) &&
                           verifyWrongMarks_[static_cast<std::size_t>(i)] != 0;
        verifyMarks_[static_cast<std::size_t>(i)] = wrong ? 2 : 1;
    }
    finalSorted_ = (verifyWrongCount_ == 0);
    if (finalSorted_) {
        statusDetail_ = L"排序完成 · 程序校验通过";
    } else {
        statusDetail_ = L"校验完成 · 发现 " + std::to_wstring(verifyWrongCount_) +
                        L" 个元素位置或数值错误（已标红）";
    }
}

void App::FinishPlayback() {
    state_ = PlayState::Completed;
    hasActiveStep_ = false;
    activeStep_ = Step{};
    activeOpText_.clear();
    stepAccum_ = 0.0;
    audio_.ClearPending();
    StartVerification();
}

App::AnimPumpResult App::PumpAnimation() {
    const auto now = std::chrono::steady_clock::now();
    constexpr double kFrameIntervalSec = 0.015;  // repaint cadence: ~62 fps
    bool requestPaint = false;
    bool active = false;

    if (state_ == PlayState::Playing) {
        double dt = std::chrono::duration<double>(now - lastTick_).count();
        lastTick_ = now;
        // Cap catch-up after an OS scheduling hiccup so the animation never
        // jumps forward by a large burst of steps in one frame.
        dt = std::clamp(dt, 0.0, 0.05);
        stepAccum_ += dt * speedSps_;
        const int count = static_cast<int>(std::floor(stepAccum_));
        bool appliedAny = false;
        bool pausedByDebug = false;
        if (count > 0) {
            stepAccum_ -= static_cast<double>(count);
            for (int k = 0; k < count && stepIndex_ < steps_.size(); ++k) {
                const Step& next = steps_[stepIndex_];
                if (next.type == StepType::DebugPause) {
                    ++stepIndex_;
                    if (!debugPauseEnabled_) continue;  // disabled: skip and keep playing
                    // Unconditionally pause at the Debug.Pause() marker, even if
                    // this frame had more steps queued. Skip the marker itself
                    // and keep the previous step's highlight / operation text,
                    // matching the paused single-step state.
                    state_ = PlayState::Paused;
                    stepAccum_ = 0.0;
                    audio_.ClearPending();
                    pausedByDebug = true;
                    break;
                }
                ApplyStepForPlayback(next, now);
                appliedAny = true;
            }
            if (appliedAny) TriggerStepAudio(activeStep_);
            if (!pausedByDebug && stepIndex_ >= steps_.size()) {
                FinishPlayback();
            }
        }
        if (pausedByDebug) {
            requestPaint = true;
        }

        if (state_ == PlayState::Playing) {
            active = true;
            const bool animating = appliedAny || AnimProgressAt(now) < 1.0f;
            if (animating &&
                std::chrono::duration<double>(now - lastPaintRequest_).count() >= kFrameIntervalSec) {
                requestPaint = true;
            }
        } else if (state_ == PlayState::Completed) {
            requestPaint = true;  // just finished: show the start of verification immediately
            active = verifying_;
        }
    } else if (state_ == PlayState::Completed && verifying_) {
        active = AdvanceVerification(now);
        if (!active) {
            requestPaint = true;  // final verified / red-misplaced frame
        } else if (std::chrono::duration<double>(now - lastPaintRequest_).count() >= kFrameIntervalSec) {
            requestPaint = true;
        }
    } else if (state_ == PlayState::Paused || state_ == PlayState::Completed) {
        active = AnimProgressAt(now) < 1.0f;
        if (active &&
            std::chrono::duration<double>(now - lastPaintRequest_).count() >= kFrameIntervalSec) {
            requestPaint = true;
        }
    }

    if (chartPanel_.ChipAnimating()) {
        active = true;
        if (std::chrono::duration<double>(now - lastPaintRequest_).count() >= kFrameIntervalSec) {
            requestPaint = true;
        }
    }

    if (requestPaint) {
        lastPaintRequest_ = now;
        animationFramePending_ = true;
        Redraw();
        return AnimPumpResult::Paint;
    }
    return active ? AnimPumpResult::Active : AnimPumpResult::Idle;
}

void App::HandleStartPause() {
    if (state_ == PlayState::Playing) {
        state_ = PlayState::Paused;
        stepAccum_ = 0.0;
        audio_.ClearPending();
        Redraw();
        return;
    }

    // A broken custom data generator owns the Start button ("重试生成").
    if (IsGeneratorErrorActive()) {
        RegenerateCurrent();
        if (IsGeneratorErrorActive()) {
            Redraw();
            return;
        }
    }

    bool fresh = false;
    if (state_ == PlayState::Completed) {
        const bool rebuildSteps = algorithmChangePending_;
        RewindPlayback(true);
        if (rebuildSteps) {
            steps_.clear();
            stepsReady_ = false;
        }
        fresh = true;
    } else if (state_ == PlayState::Error) {
        RewindPlayback(false);
        fresh = true;
    }

    if (!stepsReady_) {
        if (!PrepareSteps()) {
            Redraw();
            return;
        }
        fresh = true;
    }

    if (steps_.empty()) {
        const auto now = std::chrono::steady_clock::now();
        animStart_ = now - std::chrono::seconds(1);
        animDuration_ = 0.01f;
        lastTick_ = now;
        FinishPlayback();
        Redraw();
        return;
    }

    if (stepIndex_ >= steps_.size()) {
        const auto now = std::chrono::steady_clock::now();
        animStart_ = now - std::chrono::seconds(1);
        animDuration_ = 0.01f;
        lastTick_ = now;
        FinishPlayback();
        Redraw();
        return;
    }

    state_ = PlayState::Playing;
    stepAccum_ = fresh ? 1.0 : 0.0;
    lastTick_ = std::chrono::steady_clock::now();
    Redraw();
}

void App::HandleStep() {
    if (IsGeneratorErrorActive()) return;
    if (state_ == PlayState::Playing || state_ == PlayState::Completed || state_ == PlayState::Error) return;
    if (!stepsReady_) {
        if (!PrepareSteps()) {
            Redraw();
            return;
        }
    }
    if (steps_.empty()) {
        const auto now = std::chrono::steady_clock::now();
        animStart_ = now - std::chrono::seconds(1);
        animDuration_ = 0.01f;
        FinishPlayback();
        Redraw();
        return;
    }
    if (stepIndex_ >= steps_.size()) return;

    const auto now = std::chrono::steady_clock::now();
    state_ = PlayState::Paused;
    stepAccum_ = 0.0;
    if (steps_[stepIndex_].type == StepType::DebugPause) {
        // Skip pause marker(s): when disabled, keep going to the next real
        // operation; when enabled, stay paused with the previous highlight.
        while (stepIndex_ < steps_.size() && steps_[stepIndex_].type == StepType::DebugPause) {
            ++stepIndex_;
        }
        audio_.ClearPending();
        if (!debugPauseEnabled_ || stepIndex_ >= steps_.size()) {
            Redraw();
            return;
        }
    }
    const Step nextStep = steps_[stepIndex_];
    ApplyStepForPlayback(nextStep, now);
    TriggerStepAudio(activeStep_);
    // Stepping the final operation stays paused; pressing Continue (or Step
    // again) is required to enter the result verification phase.
    Redraw();
}

void App::HandleSkipToEnd() {
    if (IsGeneratorErrorActive()) return;
    if (state_ == PlayState::Completed || state_ == PlayState::Error) return;
    if (!stepsReady_) {
        if (!PrepareSteps()) {
            Redraw();
            return;
        }
    }
    const auto now = std::chrono::steady_clock::now();
    while (stepIndex_ < steps_.size()) {
        ApplyStep(steps_[stepIndex_], currentData_, stats_);
        ++stepIndex_;
    }
    animFrom_.resize(currentData_.size());
    animTo_.resize(currentData_.size());
    for (std::size_t i = 0; i < currentData_.size(); ++i) {
        animFrom_[i] = animTo_[i] = static_cast<float>(currentData_[i]);
    }
    animStart_ = now - std::chrono::seconds(1);
    animDuration_ = 0.01f;
    lastTick_ = now;
    stepAccum_ = 0.0;
    FinishPlayback();
    Redraw();
}

void App::HandleReset() {
    if (!IsGeneratorErrorActive()) SortEditor().ClearErrorLine();
    RewindPlayback(false);
    Redraw();
}

}  // namespace vs