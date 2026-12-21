#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/widgets/button.h"

namespace vs::ui {

// Dropdown trigger button with a built-in popup list.
//
// The widget owns its item list, the selected index, the displayed label and
// the popup state (open flag, highlighted item). The owner only feeds it the
// model data and binds one OnSelect callback; everything else - opening,
// keyboard navigation, hover highlight, placement, drawing the list and
// committing a choice - happens inside the widget.
class DropdownWidget : public ButtonWidget {
public:
    using SelectCallback = std::function<void(int index)>;

    // ---- Content owned by the dropdown --------------------------------------
    void SetItems(std::vector<std::wstring> items);
    // Index of the selected item (-1 = none of the items is selected).
    void SetSelectedIndex(int index);
    // Label shown on the trigger instead of the selected item's text (used for
    // custom / external scripts). Empty = show the selected item.
    void SetDisplayText(const std::wstring& text) {
        if (displayText_ != text) displayText_ = text;
    }
    // Logical height of the view; used to place the popup below or above the
    // trigger. Pushed by the owner in its per-frame Update().
    void SetViewHeight(float height) { viewHeight_ = height; }

    int SelectedIndex() const { return selectedIndex_; }
    int ItemCount() const { return static_cast<int>(items_.size()); }
    std::wstring DisplayText() const;

    // Raised after an item is picked (mouse click or keyboard Enter / Space).
    void SetOnSelect(SelectCallback callback) { onSelect_ = std::move(callback); }

    // ---- Popup state ---------------------------------------------------------
    bool IsOpen() const { return open_; }
    // Opens the list (no-op when there are no items) and highlights the
    // selected item.
    void Open();
    void Close();

    // Popup geometry in logical coordinates, derived from the trigger bounds.
    Gdiplus::RectF PopupRect() const;
    bool PopupContains(float x, float y) const;
    // Item index under a point inside the list, or -1.
    int ItemAt(float x, float y) const;
    // Updates the highlighted item from a pointer position. Returns true when
    // the highlight changed and a repaint is needed.
    bool UpdatePopupHover(float x, float y);
    // Commits the item at the given index: closes the list, selects the item
    // and raises OnSelect. An out-of-range index just closes the list.
    void Pick(int index);

    // Keyboard handling while the list is open: Up / Down move the highlight,
    // Enter / Space pick it, Esc closes. Returns true when the key was consumed.
    bool HandleKeyDown(WPARAM key);

    // Trigger button face.
    void Render(const UiRenderContext& ctx) const override;
    // Popup list face, drawn in the overlay pass above all panels while open.
    void RenderPopup(const UiRenderContext& ctx) const;

private:
    static constexpr float kItemHeight = 34.0f;
    static constexpr float kPopupPad = 4.0f;

    std::vector<std::wstring> items_;
    int selectedIndex_ = -1;
    std::wstring displayText_;
    bool open_ = false;
    int hoveredItem_ = -1;
    float viewHeight_ = 0.0f;
    SelectCallback onSelect_;
};

}  // namespace vs::ui
