#include "ui/widgets/dropdown.h"

#include <algorithm>

namespace vs::ui {

using namespace Gdiplus;

void DropdownWidget::SetItems(std::vector<std::wstring> items) {
    items_ = std::move(items);
    if (selectedIndex_ >= static_cast<int>(items_.size())) selectedIndex_ = -1;
    if (open_ && items_.empty()) Close();
}

void DropdownWidget::SetSelectedIndex(int index) {
    selectedIndex_ = (index >= 0 && index < static_cast<int>(items_.size())) ? index : -1;
}

std::wstring DropdownWidget::DisplayText() const {
    if (!displayText_.empty()) return displayText_;
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size())) {
        return items_[static_cast<std::size_t>(selectedIndex_)];
    }
    return L"";
}

void DropdownWidget::Open() {
    if (items_.empty()) return;
    open_ = true;
    hoveredItem_ = (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(items_.size())) ? selectedIndex_ : 0;
}

void DropdownWidget::Close() {
    open_ = false;
    hoveredItem_ = -1;
}

RectF DropdownWidget::PopupRect() const {
    const float height = static_cast<float>(items_.size()) * kItemHeight + 2.0f * kPopupPad;
    float y = bounds_.GetBottom() + 5.0f;
    if (viewHeight_ > 0.0f) {
        if (y + height > viewHeight_ - 8.0f) y = bounds_.Y - 5.0f - height;
        y = std::clamp(y, 8.0f, std::max(8.0f, viewHeight_ - 8.0f - height));
    }
    return RectF(bounds_.X, y, bounds_.Width, height);
}

bool DropdownWidget::PopupContains(float x, float y) const {
    if (!open_) return false;
    return PopupRect().Contains(x, y);
}

int DropdownWidget::ItemAt(float x, float y) const {
    const RectF box = PopupRect();
    if (x < box.X || x > box.GetRight() || y < box.Y + kPopupPad || y >= box.GetBottom() - kPopupPad) {
        return -1;
    }
    const int index = static_cast<int>((y - (box.Y + kPopupPad)) / kItemHeight);
    if (index < 0 || index >= static_cast<int>(items_.size())) return -1;
    return index;
}

bool DropdownWidget::UpdatePopupHover(float x, float y) {
    const int hover = ItemAt(x, y);
    if (hover == hoveredItem_) return false;
    hoveredItem_ = hover;
    return true;
}

void DropdownWidget::Pick(int index) {
    open_ = false;
    hoveredItem_ = -1;
    if (index < 0 || index >= static_cast<int>(items_.size())) return;
    selectedIndex_ = index;
    if (onSelect_) onSelect_(index);
}

bool DropdownWidget::HandleKeyDown(WPARAM key) {
    if (!open_) return false;
    const int count = static_cast<int>(items_.size());
    switch (key) {
        case VK_ESCAPE:
            Close();
            return true;
        case VK_UP:
            hoveredItem_ = (hoveredItem_ <= 0 ? count - 1 : hoveredItem_ - 1);
            return true;
        case VK_DOWN:
            hoveredItem_ = (hoveredItem_ + 1) % std::max(1, count);
            return true;
        case VK_RETURN:
        case VK_SPACE:
            Pick(hoveredItem_);
            return true;
        default:
            return false;
    }
}

void DropdownWidget::Render(const UiRenderContext& ctx) const {
    if (!HasFace()) return;

    Graphics& g = ctx.g;
    const RectF& rect = bounds_;
    const bool hover = open_ || ctx.IsHover(rect);
    const Color bg = open_ ? Rgb(0x13223D) : (hover ? Rgb(0x14223B) : Rgb(pal::Field));
    const Color border = (open_ || hover) ? Rgb(pal::Accent, 225) : Rgb(pal::FieldBorder);
    FillRoundedRect(g, rect, 10.0f, bg);
    DrawRoundedRect(g, rect, 10.0f, border, (open_ || hover) ? 1.3f : 1.0f);

    DrawTextInRect(g, DisplayText(), ctx.fonts.dropdown, RectF(rect.X + 13.0f, rect.Y, rect.Width - 42.0f, rect.Height),
                   Rgb(0xE2EAFA), StringAlignmentNear, StringAlignmentCenter, true);

    const float cx = rect.GetRight() - 18.0f;
    const float cy = rect.Y + rect.Height * 0.5f;
    Pen pen(open_ || hover ? Rgb(pal::AccentBright) : Rgb(0x8FA2C4), 1.8f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    if (open_) {
        g.DrawLine(&pen, cx - 4.2f, cy + 2.0f, cx, cy - 2.2f);
        g.DrawLine(&pen, cx + 4.2f, cy + 2.0f, cx, cy - 2.2f);
    } else {
        g.DrawLine(&pen, cx - 4.2f, cy - 2.0f, cx, cy + 2.2f);
        g.DrawLine(&pen, cx + 4.2f, cy - 2.0f, cx, cy + 2.2f);
    }
}

void DropdownWidget::RenderPopup(const UiRenderContext& ctx) const {
    if (!open_ || items_.empty()) return;

    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const RectF box = PopupRect();
    const int count = static_cast<int>(items_.size());

    FillRoundedRect(g, RectF(box.X - 3.0f, box.Y + 6.0f, box.Width + 6.0f, box.Height + 2.0f), 14.0f,
                    Color(75, 0, 0, 0));
    FillRoundedRect(g, RectF(box.X - 1.0f, box.Y + 3.0f, box.Width + 2.0f, box.Height + 2.0f), 12.0f,
                    Color(46, 0, 0, 0));
    FillRoundedRect(g, box, 11.0f, Rgb(pal::PopupBg));
    DrawRoundedRect(g, box, 11.0f, Rgb(pal::PopupBorder), 1.2f);

    for (int i = 0; i < count; ++i) {
        const float itemY = box.Y + kPopupPad + static_cast<float>(i) * kItemHeight;
        const RectF item(box.X + kPopupPad, itemY + 2.0f, box.Width - 2.0f * kPopupPad, 30.0f);
        const bool hovered = (i == hoveredItem_);
        const bool selected = (i == selectedIndex_);
        if (hovered) {
            FillRoundedRect(g, item, 7.0f, selected ? Rgb(0x29457F) : Rgb(pal::PopupHover));
        } else if (selected) {
            FillRoundedRect(g, item, 7.0f, Rgb(0x1B2F56));
        }
        DrawTextInRect(g, items_[static_cast<std::size_t>(i)], fonts.dropdown,
                       RectF(item.X + 12.0f, item.Y, item.Width - 42.0f, item.Height),
                       selected ? Rgb(pal::AccentBright) : (hovered ? Color(245, 248, 255) : Rgb(0xD7E1F4)),
                       StringAlignmentNear, StringAlignmentCenter, true);
        if (selected) {
            Pen pen(Rgb(pal::AccentBright), 1.9f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            pen.SetLineJoin(LineJoinRound);
            const float cx = item.GetRight() - 16.0f;
            const float cy = item.Y + item.Height * 0.5f;
            PointF pts[3] = {{cx - 4.2f, cy + 0.3f}, {cx - 1.2f, cy + 3.4f}, {cx + 4.6f, cy - 3.4f}};
            g.DrawLines(&pen, pts, 3);
        }
    }
}

}  // namespace vs::ui
