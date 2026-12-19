#include "javascript/js_debug.h"

#include <windows.h>

#include "common/text_util.h"

namespace vs {

JSValue JsDebugPrintTo(JSContext* ctx, int argc, JSValueConst* argv,
                       std::vector<std::string>& lines) {
    std::string line;
    for (int i = 0; i < argc; ++i) {
        const char* raw = JS_ToCString(ctx, argv[i]);
        if (!raw) return JS_EXCEPTION;
        if (i > 0) line.push_back(' ');
        line += raw;
        JS_FreeCString(ctx, raw);
    }
    lines.push_back(line);
    const std::wstring wide = Utf8ToWide(line);
    OutputDebugStringW((L"[VisualSort JS] " + wide + L"\n").c_str());
    return JS_UNDEFINED;
}

void InstallJsDebug(JSContext* ctx, JSCFunction* printFn) {
    JSValue global = JS_GetGlobalObject(ctx);
    JSValue debugObject = JS_NewObject(ctx);
    if (JS_IsException(debugObject)) {
        JS_FreeValue(ctx, global);
        return;
    }
    JS_SetPropertyStr(ctx, debugObject, "Print",
                      JS_NewCFunction(ctx, printFn, "Print", 1));
    JS_SetPropertyStr(ctx, global, "Debug", debugObject);  // consumes debugObject
    JS_FreeValue(ctx, global);
}

}  // namespace vs
