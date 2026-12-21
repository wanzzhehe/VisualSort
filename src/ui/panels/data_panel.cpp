#include "ui/panels/data_panel.h"

#include <algorithm>

#include "sorting/sort_types.h"
#include "ui/widgets/button.h"
#include "ui/widgets/dropdown.h"
#include "ui/widgets/num_field.h"
#include "ui/widgets/slider.h"

namespace vs::ui {

using namespace Gdiplus;

DataPanel::DataPanel() {
    regenButton_.SetLabel(L"重新生成");
    regenButton_.SetIcon(Icon::Regen);
    fullRangeButton_.SetLabel(L"全部");

    AddButton(regenButton_);
    AddButton(fullRangeButton_);
    AddButton(distDropdown_);
}

void DataPanel::Update(const UiRenderContext& ctx) {
    const UiLayout& layout = *ctx.layout;
    const DataModel& data = ctx.model->data;

    regenButton_.SetBounds(layout.btnRegen);
    fullRangeButton_.SetBounds(layout.btnFullRange);
    distDropdown_.SetBounds(layout.ddDist);
    distDropdown_.SetViewHeight(ctx.viewHeight);
    distDropdown_.SetSelectedIndex(data.distributionIndex);
    distDropdown_.SetDisplayText(L"");
    UpdateButtons(ctx);
}

void DataPanel::RenderContent(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const RectF& card = bounds_;
    const UiLayout& layout = *ctx.layout;
    const DataModel& data = ctx.model->data;

    const float ax = card.X + 16.0f;
    const float aw = card.Width - 32.0f;
    const float ay = card.Y;

    DrawTextInRect(g, L"数据与范围", fonts.cardTitle, RectF(ax, ay + 10.0f, 160.0f, 26.0f), Rgb(pal::Text),
                   StringAlignmentNear, StringAlignmentCenter);

    regenButton_.Render(ctx);

    // Size label, editable size field + unit, and slider.
    DrawTextInRect(g, L"数据规模", fonts.label, RectF(ax, ay + 42.0f, 100.0f, 18.0f), Rgb(pal::TextSecondary),
                   StringAlignmentNear, StringAlignmentCenter);
    const RectF& sizeFieldRect = layout.fields[FieldSize];
    NumFieldWidget sizeField;
    sizeField.SetBounds(sizeFieldRect);
    sizeField.Render(ctx, std::to_wstring(data.size), data.editingField == FieldSize, data.editBuffer,
                     data.editSelectAll);
    const float sizeUnitX = sizeFieldRect.GetRight() + 6.0f;
    DrawTextInRect(g, L"个元素", fonts.small,
                   RectF(sizeUnitX, sizeFieldRect.Y, std::max(0.0f, ax + aw - sizeUnitX), sizeFieldRect.Height),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);
    const float sizeT = static_cast<float>(data.size - kMinSize) / static_cast<float>(kMaxSize - kMinSize);
    SliderWidget sizeSlider;
    sizeSlider.SetBounds(layout.sliderSizeTrack);
    sizeSlider.Render(ctx, sizeT, data.sizeSliderActive);

    // Distribution + value range.
    const float ctrlY = layout.fields[FieldMin].Y;
    const float distW = layout.ddDist.Width;
    const float vx = layout.fields[FieldMin].X;
    DrawTextInRect(g, L"数据分布", fonts.small, RectF(ax, ay + 89.0f, distW, 16.0f), Rgb(pal::TextSecondary),
                   StringAlignmentNear, StringAlignmentCenter);
    DrawTextInRect(g, L"数值范围", fonts.small, RectF(vx, ay + 89.0f, aw - (vx - ax), 16.0f),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);

    distDropdown_.Render(ctx);

    const std::wstring fieldTexts[4] = {
        std::to_wstring(data.valueMin), std::to_wstring(data.valueMax),
        std::to_wstring(data.rangeL), std::to_wstring(data.rangeR)};
    for (int i = 0; i < 4; ++i) {
        NumFieldWidget field;
        field.SetBounds(layout.fields[i]);
        field.Render(ctx, fieldTexts[i], data.editingField == i, data.editBuffer, data.editSelectAll);
    }
    {
        const float sx = (layout.fields[FieldMin].GetRight() + layout.fields[FieldMax].X) * 0.5f;
        DrawTextInRect(g, L"~", fonts.label, RectF(sx - 8.0f, ctrlY, 16.0f, 34.0f), Rgb(pal::TextMuted),
                       StringAlignmentCenter, StringAlignmentCenter);
    }

    // Sorting range.
    DrawTextInRect(g, L"排序范围", fonts.label, RectF(ax, ay + 156.0f, 120.0f, 18.0f), Rgb(pal::TextSecondary),
                   StringAlignmentNear, StringAlignmentCenter);
    fullRangeButton_.Render(ctx);

    {
        const float sx = (layout.fields[FieldL].GetRight() + layout.fields[FieldR].X) * 0.5f;
        DrawTextInRect(g, L"–", fonts.label, RectF(sx - 8.0f, ctrlY + 77.0f, 16.0f, 34.0f), Rgb(pal::TextMuted),
                       StringAlignmentCenter, StringAlignmentCenter);
        const RectF hintRect(layout.fields[FieldR].GetRight() + 9.0f, layout.fields[FieldR].Y,
                             std::max(0.0f, aw - (layout.fields[FieldR].GetRight() - ax) - 9.0f), 34.0f);
        if (hintRect.Width > 40.0f) {
            DrawTextInRect(g, L"0 ≤ L ≤ R < N", fonts.tiny, hintRect, Rgb(pal::TextMuted),
                           StringAlignmentNear, StringAlignmentCenter, true);
        }
    }
}

}  // namespace vs::ui
