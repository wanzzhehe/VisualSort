#pragma once

#include <string>
#include <vector>

#include "quickjs.h"

namespace vs {

// Shared implementation of the JS `Debug.Print(...)` helper for both the
// sorting and data-generator QuickJS contexts. Arguments are converted to
// strings and joined with spaces, captured in `lines`, and forwarded to the
// Windows debugger output (OutputDebugStringW).
JSValue JsDebugPrintTo(JSContext* ctx, int argc, JSValueConst* argv,
                       std::vector<std::string>& lines);

// Installs the global `Debug` object with a `Print` method using `printFn`.
void InstallJsDebug(JSContext* ctx, JSCFunction* printFn);

}  // namespace vs
