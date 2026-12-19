#pragma once

#include "ui/core/theme.h"
#include "ui/core/ui_layout.h"
#include "ui/core/ui_model.h"
#include "ui/core/ui_types.h"

namespace vs::ui {

// Per-frame rendering context shared by all UI components.
struct UiRenderContext {
    Gdiplus::Graphics& g;
    const Fonts& fonts;

    float mouseX = -1.0f;
    float mouseY = -1.0f;
    bool mouseInside = false;
    bool popupOpen = false;
    ButtonId pressedButton = ButtonId::None;

    // Editor that should receive the blinking caret (nullptr = none).
    const void* activeEditor = nullptr;
    bool caretVisible = true;

    float viewWidth = 0.0f;
    float viewHeight = 0.0f;
    float dpiScale = 1.0f;
    bool liveResizing = false;  // true between WM_ENTERSIZEMOVE / WM_EXITSIZEMOVE

    const UiLayout* layout = nullptr;
    const UiModel* model = nullptr;

    bool IsHover(const Gdiplus::RectF& rect) const {
        return mouseInside && !popupOpen && rect.Contains(mouseX, mouseY);
    }
    bool IsPressed(const Gdiplus::RectF& rect, ButtonId id) const {
        return pressedButton == id && IsHover(rect);
    }
};

}  // namespace vs::ui
