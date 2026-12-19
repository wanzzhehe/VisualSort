#include "ui/panels/stats_panel.h"

namespace vs::ui {

void StatsPanel::Render(const UiRenderContext& ctx) const {
    static const wchar_t* kLabels[4] = {L"比较次数", L"访问次数", L"赋值次数", L"交换次数"};
    const SortStats& stats = ctx.model->stats.stats;
    const long long values[4] = {stats.compares, stats.accesses, stats.assignments, stats.swaps};
    for (int i = 0; i < 4; ++i) {
        cards_[i].SetBounds(ctx.layout->stats[i]);
        cards_[i].Configure(i, kLabels[i], values[i]);
        cards_[i].Render(ctx);
    }
}

}  // namespace vs::ui
