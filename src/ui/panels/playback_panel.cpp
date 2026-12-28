#include "ui/panels/playback_panel.h"

#include <algorithm>
#include <cmath>

#include "ui/core/numeric_ranges.h"
#include "ui/widgets/button.h"
#include "ui/widgets/icon.h"
#include "ui/widgets/num_field.h"
#include "ui/widgets/slider.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {

float SpeedToT(double speed) {
    const double minSpeed = static_cast<double>(numeric::kMinSpeed);
    const double maxSpeed = static_cast<double>(numeric::kMaxSpeed);
    const double s = std::clamp(speed, minSpeed, maxSpeed);
    return static_cast<float>(std::log(s / minSpeed) / std::log(maxSpeed / minSpeed));
}

}  // namespace

PlaybackPanel::PlaybackPanel() {
    startButton_.SetPrimary(true);
    startButton_.SetIcon(Icon::Play);
    stepButton_.SetLabel(L"单步");
    stepButton_.SetIcon(Icon::Step);
    skipButton_.SetLabel(L"直接完成");
    skipButton_.SetIcon(Icon::Skip);
    resetButton_.SetLabel(L"重置");
    resetButton_.SetIcon(Icon::Reset);

    AddButton(startButton_);
    AddButton(stepButton_);
    AddButton(skipButton_);
    AddButton(resetButton_);
}

void PlaybackPanel::Update(const UiRenderContext& ctx) {
    const UiLayout& layout = *ctx.layout;
    const PlaybackModel& model = ctx.model->playback;

    startButton_.SetBounds(layout.btnStart);
    startButton_.SetLabel(model.startLabel);
    startButton_.SetIcon(static_cast<Icon>(model.startIcon));
    stepButton_.SetBounds(layout.btnStep);
    stepButton_.SetEnabled(model.canStep);
    skipButton_.SetBounds(layout.btnSkip);
    skipButton_.SetEnabled(model.canSkip);
    resetButton_.SetBounds(layout.btnReset);
    UpdateButtons(ctx);
}

void PlaybackPanel::RenderContent(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const UiLayout& layout = *ctx.layout;
    const PlaybackModel& model = ctx.model->playback;
    const RectF& bar = bounds_;

    startButton_.Render(ctx);
    stepButton_.Render(ctx);
    skipButton_.Render(ctx);
    resetButton_.Render(ctx);

    // Step counter between reset and speed controls.
    {
        const std::wstring totalText = FormatCount(static_cast<long long>(model.stepCount));
        const std::wstring currentText = FormatCount(static_cast<long long>(model.stepIndex));
        const std::wstring full = currentText + L" / " + totalText;
        const float labelW = MeasureTextWidth(g, L"步骤", fonts.small);
        const float x = layout.btnReset.GetRight() + 12.0f;
        const float cy = layout.btnStart.Y + layout.btnStart.Height * 0.5f;
        DrawTextCentered(g, L"步骤", fonts.small, x + labelW * 0.5f, cy, Rgb(pal::TextMuted));
        const float fullW = MeasureTextWidth(g, full, fonts.labelBold);
        const float valueX = x + labelW + 9.0f;
        const float valueWidth = std::max(20.0f, layout.sliderSpeedTrack.X - valueX - 4.0f);
        if (fullW <= valueWidth) {
            DrawTextCentered(g, full, fonts.labelBold, valueX + fullW * 0.5f, cy, Rgb(0xD9E3F6));
        } else {
            DrawTextInRect(g, full, fonts.labelBold, RectF(valueX, layout.btnStart.Y, valueWidth, layout.btnStart.Height),
                           Rgb(0xD9E3F6), StringAlignmentNear, StringAlignmentCenter, true);
        }
    }

    // Speed label, editable speed field, and slider.
    const float speedT = SpeedToT(model.speedSps);
    const RectF& speedFieldRect = layout.fields[FieldSpeed];
    DrawTextInRect(g, L"动画速度（步/秒）", fonts.small,
                   RectF(layout.sliderSpeedTrack.X, speedFieldRect.Y,
                         std::max(0.0f, speedFieldRect.X - layout.sliderSpeedTrack.X - 8.0f),
                         speedFieldRect.Height),
                   Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter, true);
    const ui::DataModel& data = ctx.model->data;
    NumFieldWidget speedField;
    speedField.SetBounds(speedFieldRect);
    speedField.Render(ctx, std::to_wstring(static_cast<int>(std::lround(model.speedSps))),
                      data.editingField == FieldSpeed, data.editBuffer, data.editSelectAll);
    SliderWidget speedSlider;
    speedSlider.SetBounds(layout.sliderSpeedTrack);
    speedSlider.Render(ctx, speedT, model.sliderDrag == SliderDrag::Speed);

    // Progress line along the bottom edge.
    const float progress = model.stepCount == 0
                               ? (model.state == PlayState::Completed ? 1.0f : 0.0f)
                               : static_cast<float>(model.stepIndex) / static_cast<float>(model.stepCount);
    const RectF track(bar.X + 16.0f, bar.Y + 72.0f, bar.Width - 32.0f, 3.0f);
    FillRoundedRect(g, track, 1.5f, Rgb(0x1A2740));
    if (progress > 0.0005f) {
        const float fillW = std::max(3.0f, track.Width * std::clamp(progress, 0.0f, 1.0f));
        LinearGradientBrush brush(PointF(track.X, 0.0f), PointF(track.GetRight(), 0.0f),
                                  Rgb(pal::Accent), Rgb(pal::Cyan));
        FillRoundedRect(g, RectF(track.X, track.Y, fillW, track.Height), 1.5f, brush);
    }
}

}  // namespace vs::ui
