#include "ui/panels/script_panel.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "sorting/algo_info.h"
#include "ui/editor/code_editor.h"
#include "ui/widgets/button.h"
#include "ui/widgets/dropdown.h"
#include "ui/widgets/num_field.h"

namespace vs::ui {

using namespace Gdiplus;

namespace {

// Flat inset panel inside the rounded card: axis-aligned opaque fills without
// GDI+ antialiasing take the fast rectangle path and avoid costly alpha/path
// rasterisation on every frame.
void DrawFlatPanel(Graphics& g, const RectF& r, const Color& fill, const Color& border) {
    const SmoothingMode saved = g.GetSmoothingMode();
    g.SetSmoothingMode(SmoothingModeNone);
    SolidBrush fillBrush(fill);
    g.FillRectangle(&fillBrush, r);
    SolidBrush borderBrush(border);
    g.FillRectangle(&borderBrush, r.X, r.Y, r.Width, 1.0f);
    g.FillRectangle(&borderBrush, r.X, r.GetBottom() - 1.0f, r.Width, 1.0f);
    g.FillRectangle(&borderBrush, r.X, r.Y + 1.0f, 1.0f, r.Height - 2.0f);
    g.FillRectangle(&borderBrush, r.GetRight() - 1.0f, r.Y + 1.0f, 1.0f, r.Height - 2.0f);
    g.SetSmoothingMode(saved);
}

}  // namespace

void ScriptPanel::RenderContent(const UiRenderContext& ctx) const {
    Graphics& g = ctx.g;
    const Fonts& fonts = ctx.fonts;
    const RectF& card = bounds_;
    const UiLayout& layout = *ctx.layout;
    const ScriptModel& script = ctx.model->script;

    const float bx = card.X + 16.0f;
    const float bw = card.Width - 32.0f;
    const float by = card.Y;

    DrawTextInRect(g, L"算法与脚本", fonts.cardTitle, RectF(bx, by + 10.0f, 200.0f, 26.0f), Rgb(pal::Text),
                   StringAlignmentNear, StringAlignmentCenter);

    auto drawTab = [&](const RectF& r, bool active, bool hover, const wchar_t* label) {
        if (active) {
            FillRoundedRect(g, r, 10.0f, Rgb(0x30498B));
            DrawRoundedRect(g, r, 10.0f, Rgb(0x5E80E2, 220), 1.2f);
        } else {
            FillRoundedRect(g, r, 10.0f, hover ? Rgb(0x182744) : Rgb(0x101A2E));
            DrawRoundedRect(g, r, 10.0f, hover ? Rgb(0x344970) : Rgb(0x243350), 1.0f);
        }
        DrawTextCentered(g, label, fonts.tab, r.X + r.Width * 0.5f, r.Y + r.Height * 0.5f,
                         active ? Color(248, 250, 255) : (hover ? Rgb(0xD9E3F7) : Rgb(0x8FA0BF)));
    };

    drawTab(layout.tabBuiltin, script.activeTab == SideTab::Builtin, ctx.IsHover(layout.tabBuiltin), L"内置算法");
    drawTab(layout.tabJsSort, script.activeTab == SideTab::JsSort, ctx.IsHover(layout.tabJsSort), L"JS 排序");
    drawTab(layout.tabJsGenerator, script.activeTab == SideTab::JsGenerator, ctx.IsHover(layout.tabJsGenerator),
            L"JS 生成器");
    if (script.generatorErrorActive) {
        FillCircle(g, layout.tabJsGenerator.GetRight() - 12.0f, layout.tabJsGenerator.Y + 12.0f, 3.2f,
                   Rgb(pal::Red));
    }

    const float labelY = layout.tabBuiltin.GetBottom() + 9.0f;
    const RectF api = layout.api;

    auto drawErrorBox = [&](const std::wstring& title, const std::wstring& message) {
        DrawFlatPanel(g, api, Rgb(0x2A1F2C), Rgb(0x70414A));
        DrawTextInRect(g, title, fonts.smallBold, RectF(api.X + 12.0f, api.Y + 6.0f, api.Width - 24.0f, 16.0f),
                       Rgb(pal::Red), StringAlignmentNear, StringAlignmentCenter);
        const std::vector<std::wstring> lines = WrapText(g, message, fonts.errorText, api.Width - 24.0f, 3);
        for (std::size_t k = 0; k < lines.size(); ++k) {
            DrawTextInRect(g, lines[k], fonts.errorText,
                           RectF(api.X + 12.0f, api.Y + 23.0f + static_cast<float>(k) * 16.0f,
                                 api.Width - 24.0f, 16.0f),
                           Rgb(0xFFC6C6), StringAlignmentNear, StringAlignmentCenter);
        }
    };

    auto drawApiCard = [&]() {
        DrawFlatPanel(g, api, Rgb(0x0C1526), Rgb(0x1E2D49));
    };

    auto drawSortApi = [&]() {
        drawApiCard();
        const float x = api.X + 12.0f;
        const float y0 = api.Y + 6.0f;
        DrawTextInRect(g, L"脚本 API", fonts.smallBold, RectF(x, y0, 70.0f, 16.0f), Rgb(pal::AccentBright),
                       StringAlignmentNear, StringAlignmentCenter);
        DrawTextInRect(g, L"·  索引 0 对应排序范围起点", fonts.small,
                       RectF(x + 58.0f, y0, api.Width - 70.0f, 16.0f), Rgb(0x7D8FAF),
                       StringAlignmentNear, StringAlignmentCenter, true);
        DrawTextInRect(g, L"a.length  a.get(i)  a.set(i, v)", fonts.apiMono,
                       RectF(x, y0 + 19.0f, api.Width - 24.0f, 16.0f), Rgb(0xD6E1F7),
                       StringAlignmentNear, StringAlignmentCenter, true);
        DrawTextInRect(g, L"a.compare(i, j)  a.swap(i, j)", fonts.apiMono,
                       RectF(x, y0 + 35.0f, api.Width - 24.0f, 16.0f), Rgb(0xD6E1F7),
                       StringAlignmentNear, StringAlignmentCenter, true);
        const std::wstring cv = L"a.CompareValue(i, value)";
        DrawTextInRect(g, cv, fonts.apiMono, RectF(x, y0 + 51.0f, api.Width - 24.0f, 16.0f),
                       Rgb(0x67D8F7), StringAlignmentNear, StringAlignmentCenter, true);
        const float cvW = MeasureTextWidth(g, cv, fonts.apiMono) + 10.0f;
        DrawTextInRect(g, L"→ 元素与指定值比较", fonts.api,
                       RectF(x + cvW, y0 + 51.0f, api.Width - 24.0f - cvW, 16.0f), Rgb(0x95A8C8),
                       StringAlignmentNear, StringAlignmentCenter, true);
    };

    auto drawScriptLimits = [&]() {
        const DataModel& data = ctx.model->data;
        const RectF& stepField = layout.fields[FieldMaxSteps];
        const RectF& timeoutField = layout.fields[FieldTimeout];
        DrawTextInRect(g, L"最大步数", fonts.small,
                       RectF(stepField.X - 48.0f, stepField.Y, 44.0f, stepField.Height),
                       Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);
        NumFieldWidget stepWidget;
        stepWidget.SetBounds(stepField);
        stepWidget.Render(ctx, std::to_wstring(script.scriptMaxSteps),
                          data.editingField == FieldMaxSteps, data.editBuffer, data.editSelectAll);
        const float label2X = stepField.GetRight() + 10.0f;
        DrawTextInRect(g, L"超时(ms)", fonts.small,
                       RectF(label2X, timeoutField.Y, 48.0f, timeoutField.Height),
                       Rgb(pal::TextSecondary), StringAlignmentNear, StringAlignmentCenter);
        NumFieldWidget timeoutWidget;
        timeoutWidget.SetBounds(timeoutField);
        timeoutWidget.Render(ctx, std::to_wstring(script.scriptTimeoutMs),
                             data.editingField == FieldTimeout, data.editBuffer, data.editSelectAll);
        if (script.activeTab == SideTab::JsSort) {
            const RectF& r = layout.btnDebugPauseToggle;
            const bool on = script.debugPauseEnabled;
            const bool hover = ctx.IsHover(r);
            const bool pressed = ctx.IsPressed(r, ButtonId::DebugPauseToggle);
            const Color bg = on ? (hover ? Rgb(0x163447) : Rgb(0x112B3B))
                                : (pressed ? Rgb(0x0D1526) : (hover ? Rgb(0x182744) : Rgb(0x101A2E)));
            const Color border = on ? Rgb(pal::Cyan, hover ? 190 : 130)
                                    : (hover ? Rgb(0x344970) : Rgb(0x243350));
            const Color fg = on ? Rgb(0xC4EEFF) : (hover ? Rgb(0xD9E3F7) : Rgb(0x8FA0BF));
            FillRoundedRect(g, r, 10.0f, bg);
            DrawRoundedRect(g, r, 10.0f, border, 1.0f);
            DrawTextInRect(g, L"Debug.Pause", fonts.tinyBold,
                           RectF(r.X + 7.0f, r.Y, r.Width - 37.0f, r.Height), fg,
                           StringAlignmentNear, StringAlignmentCenter, true);
            const RectF track(r.GetRight() - 6.0f - 22.0f, r.Y + (r.Height - 12.0f) * 0.5f, 22.0f, 12.0f);
            FillRoundedRect(g, track, 6.0f, on ? Rgb(pal::Cyan, 150) : Rgb(0x22314D));
            FillCircle(g, on ? track.GetRight() - 5.5f : track.X + 5.5f, track.Y + 6.0f, 3.8f,
                       on ? Rgb(0xEAFBFF) : Rgb(0x8FA0BF));
        }
    };

    auto drawGeneratorApi = [&]() {
        drawApiCard();
        const float x = api.X + 12.0f;
        const float y0 = api.Y + 6.0f;
        DrawTextInRect(g, L"生成器 API", fonts.smallBold, RectF(x, y0, 76.0f, 16.0f), Rgb(pal::AccentBright),
                       StringAlignmentNear, StringAlignmentCenter);
        DrawTextInRect(g, L"· 自动取整并限制在 [min, max]", fonts.small,
                       RectF(x + 66.0f, y0, api.Width - 78.0f, 16.0f), Rgb(0x7D8FAF),
                       StringAlignmentNear, StringAlignmentCenter, true);
        DrawTextInRect(g, L"function generate(n, min, max) { ... }", fonts.apiMono,
                       RectF(x, y0 + 19.0f, api.Width - 24.0f, 16.0f), Rgb(0xD6E1F7),
                       StringAlignmentNear, StringAlignmentCenter, true);
        const std::wstring readFile = L"readFile(path)";
        DrawTextInRect(g, readFile, fonts.apiMono, RectF(x, y0 + 35.0f, api.Width - 24.0f, 16.0f),
                       Rgb(0x67D8F7), StringAlignmentNear, StringAlignmentCenter, true);
        const float rfW = MeasureTextWidth(g, readFile, fonts.apiMono) + 9.0f;
        DrawTextInRect(g, L"→ 读取外部文件（相对脚本所在目录）", fonts.api,
                       RectF(x + rfW, y0 + 35.0f, api.Width - 24.0f - rfW, 16.0f), Rgb(0x95A8C8),
                       StringAlignmentNear, StringAlignmentCenter, true);
        DrawTextInRect(g, L"支持导入 / 拖入 .js 文件；readFile 相对脚本目录", fonts.api,
                       RectF(x, y0 + 51.0f, api.Width - 24.0f, 16.0f), Rgb(0x95A8C8),
                       StringAlignmentNear, StringAlignmentCenter, true);
    };

    if (script.activeTab == SideTab::Builtin) {
        DrawTextInRect(g, L"选择算法", fonts.small, RectF(bx, labelY, 200.0f, 16.0f), Rgb(pal::TextSecondary),
                       StringAlignmentNear, StringAlignmentCenter);
        DropdownWidget algorithmDropdown;
        algorithmDropdown.SetBounds(layout.ddAlgo);
        algorithmDropdown.Render(ctx, script.algorithmText, script.openDropdown == DropdownId::Algorithm);

        const RectF info = layout.info;
        DrawFlatPanel(g, info, Rgb(0x0C1526), Rgb(0x1E2D49));

        const AlgoInfo& algo = GetAlgoInfo(static_cast<BuiltinAlgorithm>(std::clamp(script.builtinAlgo, 0, kBuiltinCount - 1)));
        const float ix = info.X + 14.0f;
        const float iw = info.Width - 28.0f;
        float y = info.Y + 11.0f;

        const float colW = iw / 3.0f;
        const wchar_t* labels[3] = {L"最好", L"平均", L"最坏"};
        const wchar_t* values[3] = {algo.best, algo.average, algo.worst};
        const Color valueColors[3] = {Rgb(0x86EFAC), Rgb(0xFDE68A), Rgb(0xFCA5A5)};
        for (int k = 0; k < 3; ++k) {
            const float cx = ix + static_cast<float>(k) * colW;
            DrawTextInRect(g, labels[k], fonts.infoLabel, RectF(cx, y, colW - 4.0f, 14.0f), Rgb(0x7284A4),
                           StringAlignmentNear, StringAlignmentCenter);
            DrawTextInRect(g, values[k], fonts.infoValue, RectF(cx, y + 15.0f, colW - 4.0f, 20.0f),
                           valueColors[k], StringAlignmentNear, StringAlignmentCenter, true);
        }
        y += 42.0f;

        {
            DrawTextInRect(g, L"空间复杂度", fonts.infoLabel, RectF(ix, y, 66.0f, 18.0f), Rgb(0x7284A4),
                           StringAlignmentNear, StringAlignmentCenter);
            DrawTextInRect(g, algo.space, fonts.labelBold, RectF(ix + 68.0f, y, 88.0f, 18.0f), Rgb(0xBFD1F2),
                           StringAlignmentNear, StringAlignmentCenter);
            const float sx = ix + iw * 0.55f;
            DrawTextInRect(g, L"稳定性", fonts.infoLabel, RectF(sx, y, 46.0f, 18.0f), Rgb(0x7284A4),
                           StringAlignmentNear, StringAlignmentCenter);
            DrawTextInRect(g, algo.stable ? L"稳定" : L"不稳定", fonts.labelBold,
                           RectF(sx + 44.0f, y, iw * 0.45f - 44.0f, 18.0f),
                           algo.stable ? Rgb(0x86EFAC) : Rgb(0xFCA5A5), StringAlignmentNear, StringAlignmentCenter);
        }
        y += 26.0f;
        DrawLine(g, ix, y, ix + iw, y, Rgb(0x1E2D49), 1.0f);
        y += 11.0f;

        const float bottomReserve = 30.0f;
        const float lineH = 18.5f;
        const int maxSummaryLines = std::max(1, static_cast<int>((info.GetBottom() - 10.0f - bottomReserve - y) / lineH));
        const bool showingError = script.sortErrorActive && !script.sortError.empty();
        const std::wstring summary = showingError ? script.sortError : algo.summary;
        std::vector<std::wstring> computedLines;
        const std::vector<std::wstring>* lines = nullptr;
        if (!showingError && cachedAlgo_ == script.builtinAlgo && std::fabs(cachedWidth_ - iw) < 0.5f &&
            cachedMaxLines_ == maxSummaryLines) {
            lines = &cachedSummary_;
        } else {
            computedLines = WrapText(g, summary, fonts.summary, iw, maxSummaryLines);
            if (!showingError) {
                cachedAlgo_ = script.builtinAlgo;
                cachedWidth_ = iw;
                cachedMaxLines_ = maxSummaryLines;
                cachedSummary_ = computedLines;
            }
            lines = &computedLines;
        }
        const Color summaryColor = showingError ? Rgb(0xFFB9B9) : Rgb(0xC3D0E6);
        for (std::size_t k = 0; k < lines->size(); ++k) {
            DrawTextInRect(g, (*lines)[k], fonts.summary, RectF(ix, y + static_cast<float>(k) * lineH, iw, lineH),
                           summaryColor, StringAlignmentNear, StringAlignmentCenter);
        }

        if (!(script.sortErrorActive && !script.sortError.empty())) {
            const float sy = info.GetBottom() - 28.0f;
            DrawLine(g, ix, sy - 5.0f, ix + iw, sy - 5.0f, Rgb(0x1B2942), 1.0f);
            DrawTextInRect(g, L"空格 开始/暂停  ·  S 单步  ·  F 直接完成  ·  R 重置", fonts.shortcut,
                           RectF(ix, sy + 2.0f, iw, 18.0f), Rgb(0x6A7C9D), StringAlignmentNear,
                           StringAlignmentCenter, true);
        }
        return;
    }

    if (script.activeTab == SideTab::JsSort) {
        DrawTextInRect(g, L"预设脚本", fonts.small, RectF(bx, labelY, 100.0f, 16.0f), Rgb(pal::TextSecondary),
                       StringAlignmentNear, StringAlignmentCenter);
        DropdownWidget presetDropdown;
        presetDropdown.SetBounds(layout.ddSortPreset);
        presetDropdown.Render(ctx, script.sortPresetText, script.openDropdown == DropdownId::SortPreset);
        ButtonWidget importButton;
        importButton.SetBounds(layout.btnImport);
        importButton.Render(ctx, ButtonId::ImportScript, L"导入", false, true, Icon::None);
        ButtonWidget exportButton;
        exportButton.SetBounds(layout.btnExport);
        exportButton.Render(ctx, ButtonId::ExportScript, L"导出", false, true, Icon::None);
        ButtonWidget externalButton;
        externalButton.SetBounds(layout.btnExternalEdit);
        externalButton.Render(ctx, ButtonId::ExternalEdit, L"外部编辑", false, true, Icon::None);
        ButtonWidget debugButton;
        debugButton.SetBounds(layout.btnDebugPopup);
        debugButton.Render(ctx, ButtonId::DebugOpen, L"调试输出", false, true, Icon::None);
        drawScriptLimits();

        if (script.sortEditor) script.sortEditor->Render(ctx);

        if (script.sortErrorActive && !script.sortError.empty()) {
            drawErrorBox(L"脚本执行失败", script.sortError);
        } else if (!script.fileIoError.empty()) {
            drawErrorBox(L"文件操作失败", script.fileIoError);
        } else {
            drawSortApi();
        }
        return;
    }

    // JS data generator tab.
    DrawTextInRect(g, L"预设生成器", fonts.small, RectF(bx, labelY, 100.0f, 16.0f), Rgb(pal::TextSecondary),
                   StringAlignmentNear, StringAlignmentCenter);
    {
        std::wstring modeText;
        Color modeColor = Rgb(pal::TextMuted);
        if (script.customGenerator) {
            if (script.generatorErrorActive) {
                modeText = L"● 生成器出错";
                modeColor = Rgb(pal::Red);
            } else {
                modeText = L"● 已启用自定义生成器";
                modeColor = Rgb(pal::Green);
            }
        } else {
            modeText = L"未启用 · 点击“生成”启用";
        }
        DrawTextInRect(g, modeText, fonts.tiny, RectF(bx, labelY, bw - 168.0f, 16.0f), modeColor,
                       StringAlignmentFar, StringAlignmentCenter, true);
    }
    {
        ButtonWidget externalButton;
        externalButton.SetBounds(layout.btnExternalEdit);
        externalButton.Render(ctx, ButtonId::ExternalEdit, L"外部编辑", false, true, Icon::None);
        ButtonWidget debugButton;
        debugButton.SetBounds(layout.btnDebugPopup);
        debugButton.Render(ctx, ButtonId::DebugOpen, L"调试输出", false, true, Icon::None);
    }
    DropdownWidget genDropdown;
    genDropdown.SetBounds(layout.ddGenPreset);
    genDropdown.Render(ctx, script.genPresetText, script.openDropdown == DropdownId::GeneratorPreset);
    ButtonWidget importButton;
    importButton.SetBounds(layout.btnImport);
    importButton.Render(ctx, ButtonId::ImportScript, L"导入", false, true, Icon::None);
    ButtonWidget exportButton;
    exportButton.SetBounds(layout.btnExport);
    exportButton.Render(ctx, ButtonId::ExportScript, L"导出", false, true, Icon::None);
    ButtonWidget applyButton;
    applyButton.SetBounds(layout.btnGenApply);
    applyButton.Render(ctx, ButtonId::ApplyGenerator, L"生成", true, true, Icon::None);
    drawScriptLimits();

    if (script.genEditor) script.genEditor->Render(ctx);

    if (script.generatorErrorActive && !script.generatorError.empty()) {
        drawErrorBox(L"生成器执行失败", script.generatorError);
    } else if (!script.fileIoError.empty()) {
        drawErrorBox(L"文件操作失败", script.fileIoError);
    } else {
        drawGeneratorApi();
    }
}

}  // namespace vs::ui
