// Registration-based controller actions for buttons and dropdown selections.
#include "app/app.h"

#include <utility>

namespace vs {

void App::RegisterButtonActions() {
    auto bind = [this](ButtonId id, auto&& fn) {
        buttonActions_.Register(id, std::forward<decltype(fn)>(fn));
    };

    // Playback controls.
    bind(ButtonId::Start, [this] { HandleStartPause(); });
    bind(ButtonId::Step, [this] { HandleStep(); });
    bind(ButtonId::Skip, [this] { HandleSkipToEnd(); });
    bind(ButtonId::Reset, [this] { HandleReset(); });

    // Data / appearance controls.
    bind(ButtonId::Regen, [this] {
        fileIoError_.clear();
        RegenerateCurrent();
    });
    bind(ButtonId::Sound, [this] {
        audio_.Toggle();
        if (audio_.Available()) volume_.SetPopupOpen(true);
        Redraw();
    });
    bind(ButtonId::FullRange, [this] {
        rangeL_ = 0;
        rangeR_ = cfg_.size - 1;
        SyncFieldTexts();
        sortEditor_.ClearErrorLine();
        RewindPlayback(false);
        Redraw();
    });
    bind(ButtonId::BarStyleRounded, [this] {
        barCornerStyle_ = BarCornerStyle::Rounded;
        Redraw();
    });
    bind(ButtonId::BarStyleSquare, [this] {
        barCornerStyle_ = BarCornerStyle::Square;
        Redraw();
    });

    // Sidebar tabs.
    bind(ButtonId::TabBuiltin, [this] { SetSideTab(SideTab::Builtin); });
    bind(ButtonId::TabJsSort, [this] { SetSideTab(SideTab::JsSort); });
    bind(ButtonId::TabJsGenerator, [this] { SetSideTab(SideTab::JsGenerator); });

    // Dropdown triggers.
    bind(ButtonId::DropdownDist, [this] { OpenDropdown(DropdownId::Distribution); });
    bind(ButtonId::DropdownAlgo, [this] { OpenDropdown(DropdownId::Algorithm); });
    bind(ButtonId::DropdownSortPreset, [this] { OpenDropdown(DropdownId::SortPreset); });
    bind(ButtonId::DropdownGenPreset, [this] { OpenDropdown(DropdownId::GeneratorPreset); });

    // External script file controls.
    bind(ButtonId::ImportScript, [this] { HandleImportDialog(); });
    bind(ButtonId::ExportScript, [this] { HandleExportDialog(); });
    bind(ButtonId::ExternalEdit, [this] { HandleExternalEdit(); });
    bind(ButtonId::DebugOpen, [this] {
        debugPopupVisible_ = true;
        debugFollowTail_ = true;
        debugScrollLines_ = 0;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(ButtonId::DebugClose, [this] {
        debugPopupVisible_ = false;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(ButtonId::DebugClear, [this] {
        debugText_.clear();
        debugScrollLines_ = 0;
        debugFollowTail_ = true;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(ButtonId::DebugPauseToggle, [this] {
        debugPauseEnabled_ = !debugPauseEnabled_;
        algorithmChangePending_ = true;
        fullRedrawPending_ = true;
        Redraw();
    });
    bind(ButtonId::ApplyGenerator, [this] {
        fileIoError_.clear();
        cfg_.distribution = Distribution::CustomJavaScript;
        if (activeTab_ != SideTab::JsGenerator) ActivateSideTab(SideTab::JsGenerator);
        RegenerateCurrent();
    });

    // Numeric input fields.
    bind(ButtonId::FieldMin, [this] { BeginFieldEdit(FieldMin); });
    bind(ButtonId::FieldMax, [this] { BeginFieldEdit(FieldMax); });
    bind(ButtonId::FieldL, [this] { BeginFieldEdit(FieldL); });
    bind(ButtonId::FieldR, [this] { BeginFieldEdit(FieldR); });
    bind(ButtonId::FieldSize, [this] { BeginFieldEdit(FieldSize); });
    bind(ButtonId::FieldSpeed, [this] { BeginFieldEdit(FieldSpeed); });
    bind(ButtonId::FieldMaxSteps, [this] { BeginFieldEdit(FieldMaxSteps); });
    bind(ButtonId::FieldTimeout, [this] { BeginFieldEdit(FieldTimeout); });
}

void App::RegisterDropdownActions() {
    dropdownActions_.Register(DropdownId::Distribution, [this](int index) { ApplyDistributionChoice(index); });
    dropdownActions_.Register(DropdownId::Algorithm, [this](int index) { ApplyAlgorithmChoice(index); });
    dropdownActions_.Register(DropdownId::SortPreset, [this](int index) { ApplySortPresetChoice(index); });
    dropdownActions_.Register(DropdownId::GeneratorPreset, [this](int index) { ApplyGeneratorPresetChoice(index); });
}

void App::RegisterActions() {
    RegisterButtonActions();
    RegisterDropdownActions();
}

void App::ActivateButton(ButtonId id) {
    buttonActions_.Invoke(id);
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
