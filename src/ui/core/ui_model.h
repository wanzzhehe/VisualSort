#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "sorting/sort_types.h"
#include "ui/core/gdi_utils.h"
#include "ui/core/ui_types.h"

namespace vs::ui {

class CodeEditor;

// Plain view data built by App::Render and consumed by panels / overlays.

struct HeaderModel {
    bool audioAvailable = true;
    bool audioEnabled = true;
};

struct StatsModel {
    SortStats stats;
};

struct ChartModel {
    const std::vector<int>* data = nullptr;
    const std::vector<float>* animFrom = nullptr;
    const std::vector<float>* animTo = nullptr;
    const std::vector<unsigned char>* verifyMarks = nullptr;
    int rangeL = 0;
    int rangeR = 0;
    int valueMin = 1;
    int valueMax = 999;
    std::wstring algorithmText;
    std::wstring distributionText;
    PlayState state = PlayState::Idle;
    bool finalSorted = false;
    bool verifying = false;
    bool generatorError = false;
    bool hasActiveStep = false;
    Step activeStep;
    BarCornerStyle cornerStyle = BarCornerStyle::Rounded;
    float easedProgress = 1.0f;
    float maxValue = 1.0f;
    std::wstring opText;
    Gdiplus::Color opColor = Gdiplus::Color(255, 109, 139, 255);
};

struct PlaybackModel {
    PlayState state = PlayState::Idle;
    bool generatorError = false;
    std::wstring startLabel;
    int startIcon = 1;  // Icon enum value
    bool canStep = false;
    bool canSkip = false;
    std::size_t stepIndex = 0;
    std::size_t stepCount = 0;
    double speedSps = 90.0;
    SliderDrag sliderDrag = SliderDrag::None;
};

struct DataModel {
    int size = 48;
    int valueMin = 1;
    int valueMax = 999;
    int rangeL = 0;
    int rangeR = 47;
    std::wstring distributionText;
    bool sizeSliderActive = false;
    int editingField = -1;
    std::wstring editBuffer;
    bool editSelectAll = false;
};

struct ScriptModel {
    SideTab activeTab = SideTab::Builtin;
    DropdownId openDropdown = DropdownId::None;
    const CodeEditor* sortEditor = nullptr;
    const CodeEditor* genEditor = nullptr;
    std::wstring algorithmText;
    std::wstring sortPresetText;
    std::wstring genPresetText;
    int builtinAlgo = 0;
    bool sortErrorActive = false;
    std::wstring sortError;
    bool generatorErrorActive = false;
    std::wstring generatorError;
    std::wstring fileIoError;
    bool customGenerator = false;
    int scriptMaxSteps = 0;
    int scriptTimeoutMs = 0;
    bool debugPauseEnabled = true;
};

struct VolumeModel {
    bool visible = false;
    float volume = 0.75f;
    bool dragging = false;
};

struct PopupModel {
    bool visible = false;
    const std::vector<std::wstring>* items = nullptr;
    int selected = -1;
    int hover = -1;
    Gdiplus::RectF trigger;
    Gdiplus::RectF box;
};

struct TooltipModel {
    bool visible = false;
    std::wstring text;
};

struct DebugModel {
    bool visible = false;
    const std::wstring* text = nullptr;
    int scrollLines = 0;
    bool followTail = true;
};

struct UiModel {
    HeaderModel header;
    StatsModel stats;
    ChartModel chart;
    PlaybackModel playback;
    DataModel data;
    ScriptModel script;
    VolumeModel volume;
    PopupModel popup;
    TooltipModel tooltip;
    DebugModel debug;
};

}  // namespace vs::ui
