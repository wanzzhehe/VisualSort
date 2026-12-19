#pragma once

#include <string>
#include <vector>

#include "sorting/sort_types.h"

namespace vs {

struct GeneratorResult {
    bool ok = false;
    std::vector<int> data;
    std::string error;  // UTF-8, human readable
    bool timedOut = false;
    std::vector<std::string> debugOutput;  // captured JS Debug.Print lines
};

// Executes a user-supplied JavaScript data generator with QuickJS.
// The script must define `generate(n, min, max)` and return an Array of length n.
// `baseDir` is used to resolve relative paths passed to the host `readFile(path)` helper
// (normally the directory of the imported .js generator; empty means the current directory).
GeneratorResult RunJavaScriptGenerator(const std::string& utf8Source, int count, int valueMin,
                                       int valueMax, const std::wstring& baseDir = L"",
                                       int timeoutMs = kGeneratorTimeoutMs);

}  // namespace vs
