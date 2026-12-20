#include "javascript/js_generator.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "common/text_file.h"
#include "common/text_util.h"
#include "javascript/js_debug.h"
#include "quickjs.h"

namespace vs {

namespace {

struct JsGenContext {
    const std::wstring* baseDir = nullptr;
    std::chrono::steady_clock::time_point deadline;
    int timeoutMs = 0;
    bool timedOut = false;
    std::string* debugOutput = nullptr;
};

JSValue JsDebugPrint(JSContext* ctx, JSValueConst /*thisVal*/, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsGenContext*>(JS_GetContextOpaque(ctx));
    if (!rc || !rc->debugOutput) return JS_UNDEFINED;
    return JsDebugPrintTo(ctx, argc, argv, false, *rc->debugOutput);
}

JSValue JsDebugPrintln(JSContext* ctx, JSValueConst /*thisVal*/, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsGenContext*>(JS_GetContextOpaque(ctx));
    if (!rc || !rc->debugOutput) return JS_UNDEFINED;
    return JsDebugPrintTo(ctx, argc, argv, true, *rc->debugOutput);
}

JSValue JsDebugPause(JSContext* /*ctx*/, JSValueConst /*thisVal*/, int /*argc*/,
                     JSValueConst* /*argv*/) {
    // Generators execute synchronously without playback animation.
    return JS_UNDEFINED;
}

int GenInterruptHandler(JSRuntime* /*rt*/, void* opaque) {
    auto* rc = static_cast<JsGenContext*>(opaque);
    if (!rc) return 0;
    if (std::chrono::steady_clock::now() >= rc->deadline) {
        rc->timedOut = true;
        return 1;
    }
    return 0;
}

std::string TakeException(JSContext* ctx) {
    JSValue exc = JS_GetException(ctx);
    std::string text;
    std::string message;

    const char* m = JS_ToCString(ctx, exc);
    if (m) {
        message = m;
        JS_FreeCString(ctx, m);
    }

    if (JS_IsError(ctx, exc)) {
        JSValue stack = JS_GetPropertyStr(ctx, exc, "stack");
        if (!JS_IsException(stack) && !JS_IsUndefined(stack) && !JS_IsNull(stack)) {
            const char* s = JS_ToCString(ctx, stack);
            if (s) {
                text = s;
                JS_FreeCString(ctx, s);
            }
        }
        JS_FreeValue(ctx, stack);
    }

    if (text.empty()) {
        text = message;
    } else if (!message.empty()) {
        const std::string firstLine = message.substr(0, message.find('\n'));
        if (firstLine.empty() || text.find(firstLine) == std::string::npos) {
            text = message + "\n" + text;
        }
    }

    JS_FreeValue(ctx, exc);
    return text;
}

std::string TimeoutMessage(int timeoutMs) {
    return "生成器执行超时（超过 " + std::to_string(timeoutMs) + " 毫秒），可能存在死循环";
}

std::string StripBom(const std::string& text) {
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        return text.substr(3);
    }
    return text;
}

// readFile(path): reads a UTF-8 text file relative to the imported generator's directory.
JSValue JsReadFile(JSContext* ctx, JSValueConst /*thisVal*/, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsGenContext*>(JS_GetContextOpaque(ctx));
    if (argc < 1) return JS_ThrowTypeError(ctx, "readFile(path) 需要一个路径参数");
    const char* raw = JS_ToCString(ctx, argv[0]);
    if (!raw) return JS_EXCEPTION;
    const std::wstring relative = Utf8ToWide(raw);
    JS_FreeCString(ctx, raw);
    if (relative.empty()) return JS_ThrowRangeError(ctx, "readFile(path) 的路径不能为空");

    const std::wstring baseDir = (rc && rc->baseDir) ? *rc->baseDir : std::wstring();
    const std::wstring fullPath = ResolvePathFrom(baseDir, relative);
    std::string content;
    std::wstring error;
    if (!ReadTextFileUtf8(fullPath, kMaxGeneratorFileBytes, content, error)) {
        const std::string utf8Error = WideToUtf8(error);
        return JS_ThrowInternalError(ctx, "readFile 失败：%s", utf8Error.c_str());
    }
    content = StripBom(content);
    return JS_NewStringLen(ctx, content.c_str(), content.size());
}

}  // namespace

GeneratorResult RunJavaScriptGenerator(const std::string& utf8Source, int count, int valueMin,
                                       int valueMax, const std::wstring& baseDir, int timeoutMs) {
    GeneratorResult result;
    if (count <= 0 || count > 100000) {
        result.error = "生成的元素个数无效";
        return result;
    }
    const int lo = std::min(valueMin, valueMax);
    const int hi = std::max(valueMin, valueMax);
    const std::string source = StripBom(utf8Source);

    JSRuntime* rt = JS_NewRuntime();
    if (!rt) {
        result.error = "无法初始化 QuickJS 运行时";
        return result;
    }
    JS_SetMaxStackSize(rt, 1024 * 1024);
    JSContext* ctx = JS_NewContext(rt);
    if (!ctx) {
        JS_FreeRuntime(rt);
        result.error = "无法初始化 QuickJS 上下文";
        return result;
    }

    bool ok = false;
    bool timedOut = false;
    std::string error;
    std::vector<int> data;
    std::string debugOutput;

    try {
        JsGenContext runCtx;
        runCtx.baseDir = &baseDir;
        runCtx.timeoutMs = timeoutMs;
        runCtx.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        runCtx.debugOutput = &debugOutput;
        JS_SetContextOpaque(ctx, &runCtx);
        JS_SetInterruptHandler(rt, GenInterruptHandler, &runCtx);
        InstallJsDebug(ctx, JsDebugPrint, JsDebugPrintln, JsDebugPause);

        // Host helper: readFile(path)
        JSValue global = JS_GetGlobalObject(ctx);
        JS_SetPropertyStr(ctx, global, "readFile", JS_NewCFunction(ctx, JsReadFile, "readFile", 1));
        JS_FreeValue(ctx, global);

        // 1. Evaluate the generator script.
        JSValue evalResult = JS_Eval(ctx, source.c_str(), source.size(), "<generator>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(evalResult)) {
            const std::string raw = TakeException(ctx);
            JS_FreeValue(ctx, evalResult);
            if (runCtx.timedOut) {
                timedOut = true;
                error = TimeoutMessage(timeoutMs);
            } else {
                error = raw.empty() ? "生成器脚本执行失败" : raw;
            }
        } else {
            JS_FreeValue(ctx, evalResult);

            // 2. Resolve `generate`.
            JSValue genFn = JS_Eval(ctx, "generate", 8, "<lookup>", JS_EVAL_TYPE_GLOBAL);
            if (JS_IsException(genFn)) {
                JS_FreeValue(ctx, JS_GetException(ctx));
                genFn = JS_UNDEFINED;
                error = "找不到 generate 函数：请在脚本中定义 function generate(n, min, max) { ... }";
            } else if (!JS_IsFunction(ctx, genFn)) {
                JS_FreeValue(ctx, genFn);
                genFn = JS_UNDEFINED;
                error = "全局名称 generate 不是函数：请定义 function generate(n, min, max) { ... }";
            }

            // 3. Call generate(count, lo, hi).
            if (error.empty()) {
                JSValue args[3] = {JS_NewInt32(ctx, count), JS_NewInt32(ctx, lo), JS_NewInt32(ctx, hi)};
                JSValue ret = JS_Call(ctx, genFn, JS_UNDEFINED, 3, args);
                for (JSValue& arg : args) JS_FreeValue(ctx, arg);
                if (JS_IsException(ret)) {
                    const std::string raw = TakeException(ctx);
                    JS_FreeValue(ctx, ret);
                    if (runCtx.timedOut) {
                        timedOut = true;
                        error = TimeoutMessage(timeoutMs);
                    } else {
                        error = raw.empty() ? "生成器脚本执行失败" : raw;
                    }
                } else {
                    if (!JS_IsArray(ret)) {
                        error = "generate 的返回值必须是数组（Array）";
                    } else {
                        int64_t length = 0;
                        if (JS_GetLength(ctx, ret, &length) < 0) {
                            error = TakeException(ctx);
                        } else if (length != count) {
                            error = "generate 返回的数组长度应为 " + std::to_string(count) +
                                    "，实际为 " + std::to_string(static_cast<long long>(length));
                        } else {
                            data.reserve(static_cast<std::size_t>(count));
                            bool good = true;
                            for (int i = 0; i < count && good; ++i) {
                                JSValue item = JS_GetPropertyUint32(ctx, ret, static_cast<uint32_t>(i));
                                if (JS_IsException(item)) {
                                    error = TakeException(ctx);
                                    good = false;
                                    break;
                                }
                                double number = 0.0;
                                if (JS_ToFloat64(ctx, &number, item)) {
                                    JS_FreeValue(ctx, item);
                                    error = TakeException(ctx);
                                    good = false;
                                    break;
                                }
                                JS_FreeValue(ctx, item);
                                if (!std::isfinite(number)) {
                                    error = "generate 返回的第 " + std::to_string(i) + " 项不是有限数字";
                                    good = false;
                                    break;
                                }
                                const long long rounded = std::llround(number);
                                data.push_back(static_cast<int>(std::clamp<long long>(rounded, lo, hi)));
                            }
                            if (good) ok = true;
                        }
                    }
                    JS_FreeValue(ctx, ret);
                }
                JS_FreeValue(ctx, genFn);
            }
        }
    } catch (const std::exception& e) {
        ok = false;
        error = e.what();
    }

    JS_SetInterruptHandler(rt, nullptr, nullptr);
    JS_SetContextOpaque(ctx, nullptr);
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);

    result.ok = ok;
    result.timedOut = timedOut;
    result.debugOutput = std::move(debugOutput);
    if (ok) {
        result.data = std::move(data);
        result.error.clear();
    } else {
        result.error = error.empty() ? "生成器脚本执行失败" : error;
    }
    return result;
}

}  // namespace vs
