// Registration-based controller actions for buttons and dropdown selections.
#include "app/app.h"

#include <utility>

namespace vs {

void App::BindWidgetCallbacks() {
    // Every button owns its own callback; clicking the widget (or invoking its
    // Click() for keyboard shortcuts) runs the handler directly.
    auto bind = [](ui::ButtonWidget& button, auto&& fn) { button.SetOnClick(std::forward<decltype(fn)>(fn)); };

    // Playback controls.
    bind(playbackPanel_.StartButton(), [this] { HandleStartPause(); });
    bind(playbackPanel_.StepButton(), [this] { HandleStep(); });
    bind(playbackPanel_.SkipButton(), [this] { HandleSkipToEnd(); });
    bind(playbackPanel_.ResetButton(), [this] { HandleReset(); });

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
        sortEditor_.ClearErrorLine();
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

    // Dropdown triggers.
    bind(dataPanel_.DistributionDropdown(), [this] { OpenDropdown(DropdownId::Distribution); });
    bind(scriptPanel_.AlgorithmDropdown(), [this] { OpenDropdown(DropdownId::Algorithm); });
    bind(scriptPanel_.SortPresetDropdown(), [this] { OpenDropdown(DropdownId::SortPreset); });
    bind(scriptPanel_.GeneratorPresetDropdown(), [this] { OpenDropdown(DropdownId::GeneratorPreset); });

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
        debugText_.clear();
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

void App::RegisterDropdownActions() {
    dropdownActions_.Register(DropdownId::Distribution, [this](int index) { ApplyDistributionChoice(index); });
    dropdownActions_.Register(DropdownId::Algorithm, [this](int index) { ApplyAlgorithmChoice(index); });
    dropdownActions_.Register(DropdownId::SortPreset, [this](int index) { ApplySortPresetChoice(index); });
    dropdownActions_.Register(DropdownId::GeneratorPreset, [this](int index) { ApplyGeneratorPresetChoice(index); });
}

void App::RegisterActions() {
    BindWidgetCallbacks();
    RegisterDropdownActions();
}

void App::OpenDropdown(DropdownId id) {
    openDropdown_ = id;
    const int selected = DropdownSelected(id);
    popupHover_ = selected >= 0 ? selected : 0;
    Redraw();
}

void App::ClosePopup() {
    if (openDropdown_ == DropdownId::None) return;
    openDropdown_ = DropdownId::None;
    popupHover_ = -1;
    Redraw();
}

void App::ApplyDropdown(DropdownId id, int index) {
    dropdownActions_.Invoke(id, index);
}

void App::ApplyDistributionChoice(int index) {
    const int count = DropdownCount(DropdownId::Distribution);
    if (index < 0 || index >= count) return;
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
    sortEditor_.ClearErrorLine();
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
    sortEditor_.SetText(Utf8ToWide(GetJsSortPreset(index).code));
    sortEditor_.ClearErrorLine();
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
    genEditor_.SetText(Utf8ToWide(GetJsGeneratorPreset(index).code));
    genEditor_.ClearErrorLine();
    generatorError_.clear();
    if (cfg_.distribution == Distribution::CustomJavaScript) {
        RegenerateCurrent();
    } else {
        Redraw();
    }
}

}  // namespace vs
