#pragma once

#include <string>
#include <vector>

#include "quickjs.h"

namespace vs {

// Shared implementation of the JS `Debug.Print(...)` / `Debug.Println(...)`
// helpers for both the sorting and data-generator QuickJS contexts. Arguments
// are converted to strings and joined with spaces, appended to `output`, and
// forwarded to the Windows debugger output (OutputDebugStringW).
// `Print` does not append a newline; `Println` appends '\n'.
JSValue JsDebugPrintTo(JSContext* ctx, int argc, JSValueConst* argv, bool newline,
                       std::string& output);

// Installs the global `Debug` object with `Print` and `Println` methods.
void InstallJsDebug(JSContext* ctx, JSCFunction* printFn, JSCFunction* printlnFn);

}  // namespace vs
