#pragma once

namespace vs::ui {

enum class PlayState { Idle, Playing, Paused, Completed, Error };
enum class AlgoMode { Builtin, JavaScript };
enum class BarCornerStyle { Rounded, Square };
enum class SideTab { Builtin, JsSort, JsGenerator };
enum class SliderDrag { None, Size, Speed };

// Numeric input field slots shared by FieldEditor, AppLayout and numeric rules.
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
