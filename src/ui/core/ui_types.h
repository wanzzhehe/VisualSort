#pragma once

namespace vs::ui {

enum class PlayState { Idle, Playing, Paused, Completed, Error };
enum class AlgoMode { Builtin, JavaScript };
enum class BarCornerStyle { Rounded, Square };
enum class SideTab { Builtin, JsSort, JsGenerator };
enum class SliderDrag { None, Size, Speed };
enum class DropdownId { None = -1, Distribution = 0, Algorithm = 1, SortPreset = 2, GeneratorPreset = 3 };

enum class ButtonId {
    None, Start, Step, Skip, Reset, Regen, Sound, FullRange,
    BarStyleRounded, BarStyleSquare,
    TabBuiltin, TabJsSort, TabJsGenerator,
    DropdownDist, DropdownAlgo, DropdownSortPreset, DropdownGenPreset,
    ImportScript, ExportScript, ExternalEdit, ApplyGenerator,
    DebugOpen, DebugClose, DebugClear, DebugPauseToggle,
    FieldMin, FieldMax, FieldL, FieldR, FieldSize, FieldSpeed, FieldMaxSteps, FieldTimeout, Editor
};

enum FieldSlot {
    FieldMin = 0,
    FieldMax = 1,
    FieldL = 2,
    FieldR = 3,
    FieldSize = 4,
    FieldSpeed = 5,
    FieldMaxSteps = 6,
    FieldTimeout = 7,
    FieldCount = 8
};

}  // namespace vs::ui
