#include "javascript/js_debug.h"

#include <windows.h>

#include "common/text_util.h"

namespace vs {

JSValue JsDebugPrintTo(JSContext* ctx, int argc, JSValueConst* argv, bool newline,
                       std::string& output) {
    std::string text;
    for (int i = 0; i < argc; ++i) {
        const char* raw = JS_ToCString(ctx, argv[i]);
        if (!raw) return JS_EXCEPTION;
        if (i > 0) text.push_back(' ');
        text += raw;
        JS_FreeCString(ctx, raw);
    }
    if (newline) text.push_back('\n');
    output += text;
    const std::wstring wide = Utf8ToWide(text);
    OutputDebugStringW((L"[VisualSort JS] " + wide).c_str());
    return JS_UNDEFINED;
}

void InstallJsDebug(JSContext* ctx, JSCFunction* printFn, JSCFunction* printlnFn,
                    JSCFunction* pauseFn) {
    JSValue global = JS_GetGlobalObject(ctx);
    JSValue debugObject = JS_NewObject(ctx);
    if (JS_IsException(debugObject)) {
        JS_FreeValue(ctx, global);
        return;
    }
    JS_SetPropertyStr(ctx, debugObject, "Print",
                      JS_NewCFunction(ctx, printFn, "Print", 1));
    JS_SetPropertyStr(ctx, debugObject, "Println",
                      JS_NewCFunction(ctx, printlnFn, "Println", 1));
    if (pauseFn) {
        JS_SetPropertyStr(ctx, debugObject, "Pause",
                          JS_NewCFunction(ctx, pauseFn, "Pause", 0));
    }
    JS_SetPropertyStr(ctx, global, "Debug", debugObject);  // consumes debugObject
    JS_FreeValue(ctx, global);
}

}  // namespace vs
