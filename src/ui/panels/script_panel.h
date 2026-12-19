#pragma once

#include <string>
#include <vector>

#include "ui/core/panel.h"

namespace vs::ui {

// "Algorithms & Scripts" sidebar card. Hosts three tabs:
//   * Built-in algorithms: selector + algorithm profile + shortcut hints
//   * JS sort: QuickJS sorting script editor with presets / import / export
//   * JS generator: QuickJS data generator editor, preset / import / export / apply
class ScriptPanel : public Panel {
protected:
    void RenderContent(const UiRenderContext& ctx) const override;

private:
    // Cached wrapped algorithm summary (avoids re-measuring every frame).
    mutable int cachedAlgo_ = -1;
    mutable float cachedWidth_ = -1.0f;
    mutable int cachedMaxLines_ = -1;
    mutable std::vector<std::wstring> cachedSummary_;
};

}  // namespace vs::ui
