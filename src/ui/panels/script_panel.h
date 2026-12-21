#pragma once

#include <string>
#include <vector>

#include "ui/core/panel.h"
#include "ui/widgets/button.h"
#include "ui/widgets/chip.h"
#include "ui/widgets/dropdown.h"

namespace vs::ui {

// "Algorithms & Scripts" sidebar card. Hosts three tabs:
//   * Built-in algorithms: selector + algorithm profile + shortcut hints
//   * JS sort: QuickJS sorting script editor with presets / import / export
//   * JS generator: QuickJS data generator editor, preset / import / export / apply
//
// Tabs, dropdown triggers and buttons are persistent interactive widgets; the
// controller binds their callbacks once and only keeps the per-tab visibility
// current through Update().
class ScriptPanel : public Panel {
public:
    ScriptPanel();

    ChipWidget& BuiltinTab() { return builtinTab_; }
    ChipWidget& JsSortTab() { return jsSortTab_; }
    ChipWidget& JsGeneratorTab() { return jsGeneratorTab_; }
    DropdownWidget& AlgorithmDropdown() { return algorithmDropdown_; }
    DropdownWidget& SortPresetDropdown() { return sortPresetDropdown_; }
    DropdownWidget& GeneratorPresetDropdown() { return generatorPresetDropdown_; }
    ButtonWidget& ImportButton() { return importButton_; }
    ButtonWidget& ExportButton() { return exportButton_; }
    ButtonWidget& ExternalEditButton() { return externalEditButton_; }
    ButtonWidget& DebugOutputButton() { return debugOutputButton_; }
    SwitchChipWidget& DebugPauseToggle() { return debugPauseToggle_; }
    ButtonWidget& ApplyGeneratorButton() { return applyGeneratorButton_; }

    // Refreshes the interactive widgets from the current frame: geometry,
    // per-tab visibility, selected / open state and dropdown labels.
    void Update(const UiRenderContext& ctx);

protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    ChipWidget builtinTab_{ChipWidget::Style::Tab};
    ChipWidget jsSortTab_{ChipWidget::Style::Tab};
    ChipWidget jsGeneratorTab_{ChipWidget::Style::Tab};
    DropdownWidget algorithmDropdown_;
    DropdownWidget sortPresetDropdown_;
    DropdownWidget generatorPresetDropdown_;
    ButtonWidget importButton_;
    ButtonWidget exportButton_;
    ButtonWidget externalEditButton_;
    ButtonWidget debugOutputButton_;
    SwitchChipWidget debugPauseToggle_;
    ButtonWidget applyGeneratorButton_;

    // Cached wrapped algorithm summary (avoids re-measuring every frame).
    mutable int cachedAlgo_ = -1;
    mutable float cachedWidth_ = -1.0f;
    mutable int cachedMaxLines_ = -1;
    mutable std::vector<std::wstring> cachedSummary_;
};

}  // namespace vs::ui
