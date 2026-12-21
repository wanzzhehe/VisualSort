// Widget callback binding: buttons, dropdowns (content + selection) and editors
// own their interaction logic; the controller only provides the handlers and
// the domain data the widgets display.
#include "app/app.h"

#include <utility>
#include <vector>

namespace vs {

void App::BindWidgetCallbacks() {
    // Every button owns its own callback; clicking the widget (or invoking its
    // Click() for keyboard shortcuts) runs the handler directly.
    auto bind = [](ui::ButtonWidget& button, auto&& fn) { button.SetOnClick(std::forward<decltype(fn)>(fn)); };

    // Each dropdown owns its item list and popup logic; the controller only
    // fills the static lists and handles the picked index.
    {
        std::vector<std::wstring> distributions;
        for (int i = 0; i <= kDistributionCount; ++i) {
            distributions.emplace_back(DistributionName(static_cast<Distribution>(i)));
        }
        dataPanel_.DistributionDropdown().SetItems(std::move(distributions));

        std::vector<std::wstring> algorithms;
        for (int i = 0; i < kBuiltinCount; ++i) {
            algorithms.emplace_back(GetAlgoInfo(static_cast<BuiltinAlgorithm>(i)).name);
        }
        scriptPanel_.AlgorithmDropdown().SetItems(std::move(algorithms));

        std::vector<std::wstring> sortPresets;
        for (int i = 0; i < JsSortPresetCount(); ++i) sortPresets.emplace_back(GetJsSortPreset(i).name);
        scriptPanel_.SortPresetDropdown().SetItems(std::move(sortPresets));

        std::vector<std::wstring> generatorPresets;
        for (int i = 0; i < JsGeneratorPresetCount(); ++i) {
            generatorPresets.emplace_back(GetJsGeneratorPreset(i).name);
        }
        scriptPanel_.GeneratorPresetDropdown().SetItems(std::move(generatorPresets));
    }
    dataPanel_.DistributionDropdown().SetOnSelect([this](int index) { ApplyDistributionChoice(index); });
    scriptPanel_.AlgorithmDropdown().SetOnSelect([this](int index) { ApplyAlgorithmChoice(index); });
    scriptPanel_.SortPresetDropdown().SetOnSelect([this](int index) { ApplySortPresetChoice(index); });
    scriptPanel_.GeneratorPresetDropdown().SetOnSelect([this](int index) { ApplyGeneratorPresetChoice(index); });

    // The editors report user edits themselves instead of App diffing Text().
    scriptPanel_.SortEditor().SetOnTextChanged([this] { NotifySortScriptEdited(); });
    scriptPanel_.GeneratorEditor().SetOnTextChanged([this] { NotifyGeneratorScriptEdited(); });

    // Playback controls.
    bind(playbackPanel_.StartButton(), [this] { HandleStartPause(); });
    bind(playbackPanel_.StepButton(), [this] { HandleStep(); });
    bind(playbackPanel_.SkipButton(), [this] { HandleSkipToEnd(); });
    bind(playbackPanel_.ResetButton(), [this] { HandleReset(); });

    // Custom title bar captions (right end of the header row).
    bind(headerPanel_.MinimizeButton(), [this] { ShowWindow(hwnd_, SW_MINIMIZE); });
    bind(headerPanel_.MaximizeButton(), [this] {
        ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
    });
    bind(headerPanel_.CloseButton(), [this] { PostMessageW(hwnd_, WM_CLOSE, 0, 0); });

    // Data / appearance controls.
    bind(dataPanel_.RegenButton(), [this] {
        fileIoError_.clear();
        RegenerateCurrent();
    });
    bind(headerPanel_.SoundToggle(), [this] {
        audio_.Toggle();
        if (audio_.Available()) volume_.SetPopupOpen(true);
        Redraw();
    });
    bind(dataPanel_.FullRangeButton(), [this] {
        rangeL_ = 0;
        rangeR_ = cfg_.size - 1;
        SyncFieldTexts();
        SortEditor().ClearErrorLine();
        RewindPlayback(false);
        Redraw();
    });
    bind(chartPanel_.RoundedCornerButton(), [this] {
        barCornerStyle_ = BarCornerStyle::Rounded;
        Redraw();
    });
    bind(chartPanel_.SquareCornerButton(), [this] {
        barCornerStyle_ = BarCornerStyle::Square;
        Redraw();
    });

    // Sidebar tabs.
    bind(scriptPanel_.BuiltinTab(), [this] { SetSideTab(SideTab::Builtin); });
    bind(scriptPanel_.JsSortTab(), [this] { SetSideTab(SideTab::JsSort); });
    bind(scriptPanel_.JsGeneratorTab(), [this] { SetSideTab(SideTab::JsGenerator); });

    // Dropdown triggers coordinate "one open list at a time" through the app.
    ui::DropdownWidget& distDropdown = dataPanel_.DistributionDropdown();
    ui::DropdownWidget& algoDropdown = scriptPanel_.AlgorithmDropdown();
    ui::DropdownWidget& sortPresetDropdown = scriptPanel_.SortPresetDropdown();
    ui::DropdownWidget& genPresetDropdown = scriptPanel_.GeneratorPresetDropdown();
    bind(distDropdown, [this, &distDropdown] { OpenDropdown(distDropdown); });
    bind(algoDropdown, [this, &algoDropdown] { OpenDropdown(algoDropdown); });
    bind(sortPresetDropdown, [this, &sortPresetDropdown] { OpenDropdown(sortPresetDropdown); });
    bind(genPresetDropdown, [this, &genPresetDropdown] { OpenDropdown(genPresetDropdown); });

    // External script file controls.
    bind(scriptPanel_.ImportButton(), [this] { HandleImportDialog(); });
    bind(scriptPanel_.ExportButton(), [this] { HandleExportDialog(); });
    bind(scriptPanel_.ExternalEditButton(), [this] { HandleExternalEdit(); });
    bind(scriptPanel_.DebugOutputButton(), [this] {
        debugPopupVisible_ = true;
        debugFollowTail_ = true;
        debugScrollLines_ = 0;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(debugPopup_.CloseButton(), [this] {
        debugPopupVisible_ = false;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(debugPopup_.ClearButton(), [this] {
        debugLines_.clear();
        lastDebugError_.clear();
        debugScrollLines_ = 0;
        debugFollowTail_ = true;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(scriptPanel_.DebugPauseToggle(), [this] {
        debugPauseEnabled_ = !debugPauseEnabled_;
        algorithmChangePending_ = true;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(scriptPanel_.ApplyGeneratorButton(), [this] {
        fileIoError_.clear();
        cfg_.distribution = Distribution::CustomJavaScript;
        if (activeTab_ != SideTab::JsGenerator) ActivateSideTab(SideTab::JsGenerator);
        RegenerateCurrent();
    });
}

void App::RegisterActions() {
    BindWidgetCallbacks();
}

void App::OpenDropdown(ui::DropdownWidget& dropdown) {
    if (openDropdown_ == &dropdown) return;
    if (openDropdown_) openDropdown_->Close();
    dropdown.Open();
    openDropdown_ = dropdown.IsOpen() ? &dropdown : nullptr;
    Redraw();
}

void App::ClosePopup() {
    if (!openDropdown_) return;
    openDropdown_->Close();
    openDropdown_ = nullptr;
    Redraw();
}

void App::ApplyDistributionChoice(int index) {
    if (index < 0 || index > kDistributionCount) return;
    const bool custom = (index == static_cast<int>(Distribution::CustomJavaScript));
    cfg_.distribution = static_cast<Distribution>(index);
    fileIoError_.clear();
    if (custom) {
        if (activeTab_ != SideTab::JsGenerator) ActivateSideTab(SideTab::JsGenerator);
    } else if (activeTab_ == SideTab::JsGenerator) {
        ActivateSideTab(SortAlgoTab());
    }
    RegenerateCurrent();
}

void App::ApplyAlgorithmChoice(int index) {
    builtinAlgo_ = index;
    SortEditor().ClearErrorLine();
    MarkAlgorithmChanged();
    Redraw();
}

void App::ApplySortPresetChoice(int index) {
    CancelExternalEdit(false);
    ClearImportedScriptWatch(false);
    jsPreset_ = index;
    sortScriptDisplayName_.clear();
    fileIoError_.clear();
    UnfocusEditor();
    SortEditor().SetText(Utf8ToWide(GetJsSortPreset(index).code));
    SortEditor().ClearErrorLine();
    MarkAlgorithmChanged();
    Redraw();
}

void App::ApplyGeneratorPresetChoice(int index) {
    CancelExternalEdit(true);
    ClearImportedScriptWatch(true);
    genPreset_ = index;
    genScriptDisplayName_.clear();
    generatorBaseDir_.clear();
    fileIoError_.clear();
    UnfocusEditor();
    GeneratorEditor().SetText(Utf8ToWide(GetJsGeneratorPreset(index).code));
    GeneratorEditor().ClearErrorLine();
    generatorError_.clear();
    if (cfg_.distribution == Distribution::CustomJavaScript) {
        RegenerateCurrent();
    } else {
        Redraw();
    }
}

}  // namespace vs
