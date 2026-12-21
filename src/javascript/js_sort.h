#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "sorting/sort_engine.h"

namespace vs {

// Executes a user-supplied JavaScript sorting algorithm (UTF-8) with QuickJS.
// The script must define `sort(a)`; see README.md for the SortArray API.
RunResult RunJavaScriptSort(const std::string& utf8Source, const std::vector<int>& initialData,
                            int rangeL, int rangeR, std::size_t maxSteps = kDefaultMaxSteps,
                            int timeoutMs = kJsTimeoutMs, bool debugPauseEnabled = false);

}  // namespace vs
