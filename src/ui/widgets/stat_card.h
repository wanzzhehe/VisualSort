#pragma once

#include "ui/core/panel.h"

namespace vs::ui {

// One statistic card (comparisons / accesses / assignments / swaps), derived
// from Panel so it shares the rounded card background rendering.
class StatCardWidget : public Panel {
public:
    void Configure(int iconIndex, const wchar_t* label, long long value);

protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    int iconIndex_ = 0;
    const wchar_t* label_ = L"";
    long long value_ = 0;
};

}  // namespace vs::ui
