#include "app/app.h"
#include "app/app_helpers.h"

#include <algorithm>
#include <cwctype>
#include <exception>
#include <iterator>
#include <string>
#include <vector>

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlwapi.h>

#include "common/text_file.h"
#include "common/text_util.h"

namespace vs {

using namespace Gdiplus;
using namespace detail;

void App::ActivateSideTab(SideTab tab) {
    if (activeTab_ == tab) return;
    UnfocusEditor();
    const AlgoMode previousMode = algoMode_;
    if (tab == SideTab::Builtin) {
        algoMode_ = AlgoMode::Builtin;
    } else if (tab == SideTab::JsSort) {
        algoMode_ = AlgoMode::JavaScript;
    }
    // JsGenerator only changes the editor view and keeps the last sort algorithm mode.
    activeTab_ = tab;
    if (openDropdown_) {
        openDropdown_->Close();
        openDropdown_ = nullptr;
    }
    UpdateLayout();
    if (algoMode_ != previousMode) MarkAlgorithmChanged();
}

void App::MarkAlgorithmChanged() {
    if (state_ == PlayState::Playing || state_ == PlayState::Paused ||
        state_ == PlayState::Completed) {
        // Keep the in-flight / displayed run intact; the newly selected
        // algorithm or script is picked up on the next fresh run or after reset.
        algorithmChangePending_ = true;
        return;
    }
    RewindPlayback(false);
}

void App::SetSideTab(SideTab tab) {
    if (activeTab_ == tab) return;
    ActivateSideTab(tab);
    fileIoError_.clear();
    if (activeTab_ != SideTab::JsSort) SortEditor().ClearErrorLine();
    Redraw();
}

bool App::GenerateDataFromConfig() {
    std::vector<int> generated;
    if (cfg_.distribution == Distribution::CustomJavaScript) {
        const GeneratorResult result = RunJavaScriptGenerator(
            WideToUtf8(GeneratorEditor().Text()), cfg_.size, cfg_.valueMin, cfg_.valueMax, generatorBaseDir_,
            scriptTimeoutMs_);
        AppendDebugOutput(result.debugOutput);
        if (!result.ok) {
            generatorError_ = Utf8ToWide(result.error);
            GeneratorEditor().SetErrorLine(ParseErrorLineFromMessage(result.error));
            if (activeTab_ != SideTab::JsGenerator) ActivateSideTab(SideTab::JsGenerator);
            RewindPlayback(false);
            return false;
        }
        generatorError_.clear();
        GeneratorEditor().ClearErrorLine();
        generated = result.data;
    } else {
        generatorError_.clear();
        GeneratorEditor().ClearErrorLine();
        try {
            generated = GenerateData(cfg_, rng_);
        } catch (const std::exception& e) {
            fileIoError_ = Utf8ToWide(e.what());
            RewindPlayback(false);
            return false;
        }
    }
    initialData_ = std::move(generated);
    SyncFieldTexts();
    RewindPlayback(false);
    return true;
}

void App::RegenerateCurrent() {
    ClampRangesToSize();
    GenerateDataFromConfig();
    Redraw();
}

void App::BeginFieldEdit(int fieldIndex) {
    if (fieldIndex < 0 || fieldIndex >= FieldCount) return;
    UnfocusEditor();
    fieldEditor_.Begin(fieldIndex);
    ClearPressedButton();
    Redraw();
}

void App::CancelFieldEdit() {
    if (!fieldEditor_.IsEditing()) return;
    fieldEditor_.Cancel();
    Redraw();
}

void App::CommitFieldEdit() {
    if (!fieldEditor_.IsEditing()) return;
    const FieldEditor::CommitResult edit = fieldEditor_.Commit();
    const int field = edit.field;
    const int value = edit.value;
    const bool hasInput = edit.hasInput;

    // Data size and playback speed have independent apply paths.
    if (hasInput) {
        if (field == FieldSize) {
            ApplySizeValue(ui::numeric::ClampSize(value));
            return;
        }
        if (field == FieldSpeed) {
            ApplySpeedValue(ui::numeric::ClampSpeed(value));
            return;
        }
        if (field == FieldMaxSteps) {
            scriptMaxSteps_ = ui::numeric::ClampScriptMaxSteps(value);
            SyncFieldTexts();
            Redraw();
            return;
        }
        if (field == FieldTimeout) {
            scriptTimeoutMs_ = ui::numeric::ClampScriptTimeoutMs(value);
            SyncFieldTexts();
            Redraw();
            return;
        }
    }

    // Snapshot so a failing custom generator can roll back the config while
    // keeping the previously generated array consistent with the fields.
    const DataConfig oldCfg = cfg_;
    const int oldRangeL = rangeL_;
    const int oldRangeR = rangeR_;

    bool regenerate = false;
    bool resetOnly = false;

    if (hasInput) {
        if (field == FieldMin || field == FieldMax) {
            const int oldMin = cfg_.valueMin;
            const int oldMax = cfg_.valueMax;
            ui::numeric::ApplyValueField(field == FieldMin, value, cfg_.valueMin, cfg_.valueMax);
            regenerate = (cfg_.valueMin != oldMin || cfg_.valueMax != oldMax);
        } else if (field == FieldL || field == FieldR) {
            const int oldL = rangeL_;
            const int oldR = rangeR_;
            ui::numeric::ApplyIndexField(field == FieldL, cfg_.size, value, rangeL_, rangeR_);
            resetOnly = (rangeL_ != oldL || rangeR_ != oldR);
        }
    }

    SyncFieldTexts();
    if (regenerate) {
        fileIoError_.clear();
        if (!GenerateDataFromConfig()) {
            cfg_ = oldCfg;
            rangeL_ = oldRangeL;
            rangeR_ = oldRangeR;
            SyncFieldTexts();
        }
        Redraw();
    } else if (resetOnly) {
        SortEditor().ClearErrorLine();
        RewindPlayback(false);
        Redraw();
    } else {
        Redraw();
    }
}

void App::UpdateSizeFromX(float x) {
    const float t = SliderT(layout_.sliderSizeTrack, x);
    const int newSize = ui::numeric::SizeFromNormalized(t);
    if (newSize != cfg_.size) ApplySizeValue(newSize);
}

void App::ApplySizeValue(int newSize) {
    newSize = ui::numeric::ClampSize(newSize);
    if (newSize == cfg_.size) {
        SyncFieldTexts();
        Redraw();
        return;
    }
    const DataConfig oldCfg = cfg_;
    const int oldRangeL = rangeL_;
    const int oldRangeR = rangeR_;

    const int oldSize = cfg_.size;
    ui::numeric::ResizeRange(oldSize, newSize, rangeL_, rangeR_);
    cfg_.size = newSize;
    fileIoError_.clear();
    if (!GenerateDataFromConfig()) {
        // Keep the old data/bounds intact when a custom generator fails.
        cfg_ = oldCfg;
        rangeL_ = oldRangeL;
        rangeR_ = oldRangeR;
        SyncFieldTexts();
    }
    Redraw();
}

void App::UpdateSpeedFromX(float x) {
    const float t = SliderT(layout_.sliderSpeedTrack, x);
    ApplySpeedValue(ui::numeric::SpeedFromSliderPosition(t));
}

void App::ApplySpeedValue(int newSpeed) {
    speedSps_ = static_cast<double>(ui::numeric::ClampSpeed(newSpeed));
    if (state_ == PlayState::Playing) lastTick_ = std::chrono::steady_clock::now();
    SyncFieldTexts();
    Redraw();
}

void App::HandleImportDialog() {
    if (!IsJsTabActive()) return;
    wchar_t fileBuffer[4096] = {0};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"JavaScript 脚本 (*.js)\0*.js\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = static_cast<DWORD>(std::size(fileBuffer));
    ofn.lpstrTitle = (activeTab_ == SideTab::JsGenerator) ? L"导入自定义数据生成器" : L"导入自定义排序算法";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&ofn)) {
        ImportScriptFile(fileBuffer);
    }
}

void App::HandleExportDialog() {
    if (!IsJsTabActive()) return;
    wchar_t fileBuffer[4096] = {0};
    const bool generator = (activeTab_ == SideTab::JsGenerator);
    const std::wstring suggested = generator ? L"generator.js" : L"sort.js";
    suggested.copy(fileBuffer, std::size(fileBuffer) - 1);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFilter = L"JavaScript 脚本 (*.js)\0*.js\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuffer;
    ofn.nMaxFile = static_cast<DWORD>(std::size(fileBuffer));
    ofn.lpstrTitle = generator ? L"导出自定义数据生成器" : L"导出自定义排序算法";
    ofn.lpstrDefExt = L"js";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (GetSaveFileNameW(&ofn)) {
        ExportScriptFile(fileBuffer);
    }
}

void App::UpdateExternalEditTimer() {
    const bool anyActive = externalEditActive_[0] || externalEditActive_[1] ||
                           !importedScriptPath_[0].empty() || !importedScriptPath_[1].empty();
    if (anyActive && !externalEditTimerOn_ && hwnd_) {
        SetTimer(hwnd_, kTimerExternalEdit, 400, nullptr);
        externalEditTimerOn_ = true;
    } else if (!anyActive && externalEditTimerOn_) {
        if (hwnd_) KillTimer(hwnd_, kTimerExternalEdit);
        externalEditTimerOn_ = false;
    }
}

void App::CancelExternalEdit(bool generator) {
    const int slot = generator ? 1 : 0;
    if (!externalEditActive_[slot]) return;
    externalEditActive_[slot] = false;
    externalEditLastUtf8_[slot].clear();
    UpdateExternalEditTimer();
}

void App::ClearImportedScriptWatch(bool generator) {
    const int slot = generator ? 1 : 0;
    if (importedScriptPath_[slot].empty()) return;
    importedScriptPath_[slot].clear();
    importedScriptLastUtf8_[slot].clear();
    UpdateExternalEditTimer();
}

void App::PollImportedScripts() {
    bool changed = false;
    for (int slot = 0; slot < 2; ++slot) {
        if (importedScriptPath_[slot].empty()) continue;
        std::string content;
        std::wstring error;
        // A transient read failure can happen while an editor saves the file;
        // retry on the next poll tick.
        if (!ReadTextFileUtf8(importedScriptPath_[slot], 512 * 1024, content, error)) continue;
        if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
            static_cast<unsigned char>(content[1]) == 0xBB &&
            static_cast<unsigned char>(content[2]) == 0xBF) {
            content.erase(0, 3);
        }
        if (content == importedScriptLastUtf8_[slot]) continue;
        importedScriptLastUtf8_[slot] = content;
        const std::wstring text = Utf8ToWide(content);
        if (slot == 1) {
            GeneratorEditor().SetText(text);
            GeneratorEditor().ClearErrorLine();
            genPreset_ = -1;
            generatorError_.clear();
            fileIoError_.clear();
            if (cfg_.distribution == Distribution::CustomJavaScript) {
                RegenerateCurrent();
            } else {
                Redraw();
            }
        } else {
            SortEditor().SetText(text);
            SortEditor().ClearErrorLine();
            jsPreset_ = -1;
            fileIoError_.clear();
            MarkAlgorithmChanged();
            Redraw();
        }
        changed = true;
    }
    if (changed) {
        fullRedrawPending_ = true;
        Redraw();
    }
}

void App::ApplyExternalScriptText(bool generator, const std::wstring& text) {
    if (generator) {
        if (GeneratorEditor().Text() == text) return;
        GeneratorEditor().SetText(text);
        GeneratorEditor().ClearErrorLine();
        genPreset_ = -1;
        genScriptDisplayName_.clear();
        generatorError_.clear();
        fileIoError_.clear();
        if (cfg_.distribution == Distribution::CustomJavaScript) {
            RegenerateCurrent();
        } else {
            Redraw();
        }
    } else {
        if (SortEditor().Text() == text) return;
        SortEditor().SetText(text);
        SortEditor().ClearErrorLine();
        jsPreset_ = -1;
        sortScriptDisplayName_.clear();
        fileIoError_.clear();
        MarkAlgorithmChanged();
        Redraw();
    }
}

void App::PollExternalEdits() {
    PollImportedScripts();
    bool anyActive = false;
    bool changed = false;
    for (int slot = 0; slot < 2; ++slot) {
        if (!externalEditActive_[slot]) continue;
        anyActive = true;
        std::string content;
        std::wstring error;
        const std::wstring& path = externalEditPath_[slot];
        // A transient read failure can happen while the editor is mid-save;
        // simply retry on the next poll tick.
        if (!ReadTextFileUtf8(path, 512 * 1024, content, error)) continue;
        if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
            static_cast<unsigned char>(content[1]) == 0xBB &&
            static_cast<unsigned char>(content[2]) == 0xBF) {
            content.erase(0, 3);
        }
        if (content == externalEditLastUtf8_[slot]) continue;
        externalEditLastUtf8_[slot] = content;
        ApplyExternalScriptText(slot == 1, Utf8ToWide(content));
        changed = true;
    }
    if (!anyActive) UpdateExternalEditTimer();
    if (changed) {
        fullRedrawPending_ = true;
        Redraw();
    }
}

void App::HandleExternalEdit() {
    if (!IsJsTabActive()) return;
    if (externalEditTimerOn_) PollExternalEdits();
    fileIoError_.clear();
    const bool generator = activeTab_ == SideTab::JsGenerator;
    const int slot = generator ? 1 : 0;
    const std::wstring text = ActiveEditor().Text();
    const std::string utf8 = WideToUtf8(text);

    // If the current script came from an imported external file, edit that
    // source file directly instead of creating a temporary copy.
    const bool directImported = !importedScriptPath_[slot].empty();
    std::wstring dir;
    std::wstring path;
    if (directImported) {
        path = importedScriptPath_[slot];
        dir = DirectoryOf(path);
    } else {
        wchar_t tempBuffer[MAX_PATH] = {0};
        const DWORD tempLen = GetTempPathW(MAX_PATH, tempBuffer);
        if (tempLen == 0 || tempLen >= MAX_PATH) {
            fileIoError_ = L"无法获取临时目录，无法调用外部编辑器";
            Redraw();
            return;
        }
        dir = tempBuffer;
        dir += L"VisualSort";
        CreateDirectoryW(dir.c_str(), nullptr);
        path = dir;
        path += generator ? L"\\generator_" : L"\\sort_";
        path += std::to_wstring(GetCurrentProcessId());
        path += L".js";

        std::wstring error;
        if (!WriteTextFileUtf8(path, utf8, error)) {
            fileIoError_ = L"无法创建外部编辑临时文件：" + error;
            Redraw();
            return;
        }
    }

    auto launch = [&](const wchar_t* verb, const wchar_t* file, const wchar_t* params) {
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_FLAG_NO_UI;
        sei.hwnd = hwnd_;
        sei.lpVerb = verb;
        sei.lpFile = file;
        sei.lpParameters = params;
        sei.lpDirectory = dir.c_str();
        sei.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&sei)) return false;
        if (sei.hProcess) CloseHandle(sei.hProcess);
        return true;
    };
    // Prefer the user's chosen/default app for .js when it is a real editor,
    // but never use "open" when it resolves to Windows Script Host (which
    // would execute the script). Otherwise use the "edit" verb (Notepad by
    // default), then fall back to Notepad explicitly.
    bool useOpenAssociation = false;
    {
        wchar_t assocExe[1024] = {0};
        DWORD assocLen = static_cast<DWORD>(std::size(assocExe));
        if (SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, L".js", L"open",
                                        assocExe, &assocLen))) {
            std::wstring name = FileNameOf(assocExe);
            for (wchar_t& ch : name) ch = static_cast<wchar_t>(std::towlower(ch));
            useOpenAssociation = (name != L"wscript.exe" && name != L"cscript.exe");
        }
    }
    bool launched = false;
    if (useOpenAssociation) launched = launch(L"open", path.c_str(), nullptr);
    if (!launched) launched = launch(L"edit", path.c_str(), nullptr);
    if (!launched) {
        const std::wstring quoted = L"\"" + path + L"\"";
        launched = launch(L"open", L"notepad.exe", quoted.c_str());
    }
    if (!launched) {
        fileIoError_ = L"无法调用外部编辑器，请检查 .js 文件的“编辑”关联";
        Redraw();
        return;
    }

    if (!directImported) {
        externalEditActive_[slot] = true;
        externalEditPath_[slot] = path;
        externalEditLastUtf8_[slot] = utf8;
    }
    UpdateExternalEditTimer();
    Redraw();
}

void App::ImportScriptFile(const std::wstring& path) {
    if (!IsJsTabActive()) return;
    CancelExternalEdit(activeTab_ == SideTab::JsGenerator);
    fileIoError_.clear();
    const std::wstring fullPath = ResolvePathFrom(L"", path);
    std::string content;
    std::wstring error;
    if (!ReadTextFileUtf8(fullPath, 512 * 1024, content, error)) {
        fileIoError_ = L"导入失败：" + error;
        Redraw();
        return;
    }
    if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
        static_cast<unsigned char>(content[1]) == 0xBB && static_cast<unsigned char>(content[2]) == 0xBF) {
        content.erase(0, 3);
    }
    const std::wstring text = Utf8ToWide(content);
    const std::wstring name = FileNameOf(fullPath);
    const int watchSlot = activeTab_ == SideTab::JsGenerator ? 1 : 0;
    importedScriptPath_[watchSlot] = fullPath;
    importedScriptLastUtf8_[watchSlot] = content;
    UpdateExternalEditTimer();

    if (activeTab_ == SideTab::JsGenerator) {
        genPreset_ = -1;
        genScriptDisplayName_ = name;
        generatorBaseDir_ = DirectoryOf(fullPath);
        UnfocusEditor();
        GeneratorEditor().SetText(text);
        GeneratorEditor().ClearErrorLine();
        generatorError_.clear();
        if (cfg_.distribution == Distribution::CustomJavaScript) {
            RegenerateCurrent();
        } else {
            Redraw();
        }
    } else {
        jsPreset_ = -1;
        sortScriptDisplayName_ = name;
        UnfocusEditor();
        SortEditor().SetText(text);
        SortEditor().ClearErrorLine();
        MarkAlgorithmChanged();
        Redraw();
    }
}

void App::ExportScriptFile(const std::wstring& path) {
    if (!IsJsTabActive()) return;
    fileIoError_.clear();
    const std::wstring fullPath = ResolvePathFrom(L"", path);
    std::wstring error;
    if (!WriteTextFileUtf8(fullPath, WideToUtf8(ActiveEditor().Text()), error)) {
        fileIoError_ = L"导出失败：" + error;
    }
    Redraw();
}

void App::OnFilesDropped(const std::vector<std::wstring>& paths) {
    fullRedrawPending_ = true;
    for (const std::wstring& path : paths) {
        if (!HasExtension(path, L".js")) continue;
        // Dropping on the built-in tab imports the file as a JS sorting script.
        if (activeTab_ == SideTab::Builtin) ActivateSideTab(SideTab::JsSort);
        ImportScriptFile(path);
        return;
    }
}

}  // namespace vs