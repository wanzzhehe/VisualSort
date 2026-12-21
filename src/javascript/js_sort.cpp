#include "javascript/js_sort.h"

#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "javascript/js_debug.h"
#include "quickjs.h"

namespace vs {

namespace {

struct JsRunContext {
    Recorder* recorder = nullptr;
    JSClassID arrayClassId = 0;
    std::chrono::steady_clock::time_point deadline;
    std::size_t maxSteps = 0;
    int timeoutMs = 0;
    bool limitHit = false;
    bool timedOut = false;
    bool debugPauseEnabled = false;
    std::string* debugOutput = nullptr;
};

JSValue JsDebugPrint(JSContext* ctx, JSValueConst /*thisVal*/, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    if (!rc || !rc->debugOutput) return JS_UNDEFINED;
    return JsDebugPrintTo(ctx, argc, argv, false, *rc->debugOutput);
}

JSValue JsDebugPrintln(JSContext* ctx, JSValueConst /*thisVal*/, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    if (!rc || !rc->debugOutput) return JS_UNDEFINED;
    return JsDebugPrintTo(ctx, argc, argv, true, *rc->debugOutput);
}

int JsInterruptHandler(JSRuntime* /*rt*/, void* opaque) {
    auto* rc = static_cast<JsRunContext*>(opaque);
    if (!rc || !rc->recorder) return 0;
    if (rc->recorder->stepCount() >= rc->maxSteps) {
        rc->limitHit = true;
        return 1;
    }
    if (std::chrono::steady_clock::now() >= rc->deadline) {
        rc->timedOut = true;
        return 1;
    }
    return 0;
}

JSValue ThrowStepLimit(JSContext* ctx, JsRunContext* rc) {
    rc->limitHit = true;
    return JS_ThrowRangeError(ctx, "操作步数超过上限 (%zu 步)，已中止执行", rc->maxSteps);
}

JSValue JsDebugPause(JSContext* ctx, JSValueConst /*thisVal*/, int /*argc*/, JSValueConst* /*argv*/) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    if (!rc || !rc->recorder) return JS_UNDEFINED;
    if (!rc->debugPauseEnabled) return JS_UNDEFINED;
    try {
        rc->recorder->debugPause();
        return JS_UNDEFINED;
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

Recorder* RecorderFromThis(JSContext* ctx, JSValueConst thisVal) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    if (!rc) return nullptr;
    return static_cast<Recorder*>(JS_GetOpaque2(ctx, thisVal, rc->arrayClassId));
}

bool ReadIndex(JSContext* ctx, JSValueConst value, int length, int& out) {
    double d = 0.0;
    if (JS_ToFloat64(ctx, &d, value)) return false;
    if (!std::isfinite(d) || std::floor(d) != d || d < 0.0 || d >= static_cast<double>(length)) {
        JS_ThrowRangeError(ctx, "下标越界：需要 0 <= 下标 < a.length (%d)", length);
        return false;
    }
    out = static_cast<int>(d);
    return true;
}

bool ReadNewValue(JSContext* ctx, JSValueConst value, int& out) {
    double d = 0.0;
    if (JS_ToFloat64(ctx, &d, value)) return false;
    if (!std::isfinite(d) || d < 0.0 || d > static_cast<double>(kMaxStepValue)) {
        JS_ThrowRangeError(ctx, "a.set(i, v) 的值需要是 0 到 65535 之间的数字");
        return false;
    }
    out = static_cast<int>(std::llround(d));
    return true;
}

bool ReadFiniteNumber(JSContext* ctx, JSValueConst value, const char* api, double& out) {
    double d = 0.0;
    if (JS_ToFloat64(ctx, &d, value)) return false;
    if (!std::isfinite(d)) {
        JS_ThrowRangeError(ctx, "%s 的比较值必须是有限数字", api);
        return false;
    }
    out = d;
    return true;
}

JSValue JsGet(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    if (argc < 1) return JS_ThrowTypeError(ctx, "a.get(i) 需要一个参数 i");
    int idx = 0;
    if (!ReadIndex(ctx, argv[0], rec->length(), idx)) return JS_EXCEPTION;
    try {
        return JS_NewInt32(ctx, rec->get(idx));
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

JSValue JsSet(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    if (argc < 2) return JS_ThrowTypeError(ctx, "a.set(i, v) 需要两个参数 i 和 v");
    int idx = 0;
    int value = 0;
    if (!ReadIndex(ctx, argv[0], rec->length(), idx)) return JS_EXCEPTION;
    if (!ReadNewValue(ctx, argv[1], value)) return JS_EXCEPTION;
    try {
        rec->set(idx, value);
        return JS_UNDEFINED;
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

JSValue JsCompare(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    if (argc < 2) return JS_ThrowTypeError(ctx, "a.compare(i, j) 需要两个参数 i 和 j");
    int a = 0, b = 0;
    if (!ReadIndex(ctx, argv[0], rec->length(), a)) return JS_EXCEPTION;
    if (!ReadIndex(ctx, argv[1], rec->length(), b)) return JS_EXCEPTION;
    try {
        return JS_NewInt32(ctx, rec->compare(a, b));
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

JSValue JsCompareValue(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    if (argc < 2) return JS_ThrowTypeError(ctx, "a.CompareValue(idx, value) 需要两个参数 idx 和 value");
    int idx = 0;
    double value = 0.0;
    if (!ReadIndex(ctx, argv[0], rec->length(), idx)) return JS_EXCEPTION;
    if (!ReadFiniteNumber(ctx, argv[1], "a.CompareValue(idx, value)", value)) return JS_EXCEPTION;
    try {
        return JS_NewInt32(ctx, rec->compareValue(idx, value));
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

JSValue JsSwap(JSContext* ctx, JSValueConst thisVal, int argc, JSValueConst* argv) {
    auto* rc = static_cast<JsRunContext*>(JS_GetContextOpaque(ctx));
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    if (argc < 2) return JS_ThrowTypeError(ctx, "a.swap(i, j) 需要两个参数 i 和 j");
    int a = 0, b = 0;
    if (!ReadIndex(ctx, argv[0], rec->length(), a)) return JS_EXCEPTION;
    if (!ReadIndex(ctx, argv[1], rec->length(), b)) return JS_EXCEPTION;
    try {
        rec->swap(a, b);
        return JS_UNDEFINED;
    } catch (const StepLimitError&) {
        return ThrowStepLimit(ctx, rc);
    } catch (const SortError& e) {
        return JS_ThrowRangeError(ctx, "%s", e.what());
    }
}

JSValue JsLengthGetter(JSContext* ctx, JSValueConst thisVal) {
    Recorder* rec = RecorderFromThis(ctx, thisVal);
    if (!rec) return JS_EXCEPTION;
    return JS_NewInt32(ctx, rec->length());
}

void AddMethod(JSContext* ctx, JSValueConst obj, const char* name, JSCFunction* fn, int args) {
    JSValue method = JS_NewCFunction(ctx, fn, name, args);
    if (JS_IsException(method)) return;
    JS_SetPropertyStr(ctx, obj, name, method);  // consumes method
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

std::string StepLimitMessage(std::size_t maxSteps) {
    return "操作步数超过上限 (" + std::to_string(maxSteps) + " 步)，已中止执行";
}

std::string TimeoutMessage(int timeoutMs) {
    return "脚本执行超时（超过 " + std::to_string(timeoutMs) + " 毫秒），可能存在死循环";
}

}  // namespace

RunResult RunJavaScriptSort(const std::string& utf8Source, const std::vector<int>& initialData,
                            int rangeL, int rangeR, std::size_t maxSteps, int timeoutMs,
                            bool debugPauseEnabled) {
    RunResult result;

    std::string source = utf8Source;
    if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
        static_cast<unsigned char>(source[1]) == 0xBB && static_cast<unsigned char>(source[2]) == 0xBF) {
        source.erase(0, 3);
    }

    std::vector<int> data = initialData;
    std::vector<Step> steps;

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
    bool limitHit = false;
    bool timedOut = false;
    std::string error;
    std::string debugOutput;

    try {
        Recorder recorder(data, rangeL, rangeR, steps, maxSteps);
        JsRunContext runCtx;
        runCtx.recorder = &recorder;
        runCtx.maxSteps = maxSteps;
        runCtx.timeoutMs = timeoutMs;
        runCtx.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        runCtx.debugPauseEnabled = debugPauseEnabled;
        runCtx.debugOutput = &debugOutput;
        JS_SetContextOpaque(ctx, &runCtx);
        JS_SetInterruptHandler(rt, JsInterruptHandler, &runCtx);
        InstallJsDebug(ctx, JsDebugPrint, JsDebugPrintln, JsDebugPause);

        JSClassID classId = 0;
        JS_NewClassID(rt, &classId);
        JSClassDef classDef{};
        classDef.class_name = "SortArray";
        if (JS_NewClass(rt, classId, &classDef) < 0) {
            throw SortError("无法注册 SortArray 类型");
        }
        runCtx.arrayClassId = classId;

        // 1. Evaluate the user's script.
        JSValue evalResult = JS_Eval(ctx, source.c_str(), source.size(), "<custom>", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(evalResult)) {
            const std::string raw = TakeException(ctx);
            if (runCtx.limitHit) {
                limitHit = true;
                error = StepLimitMessage(maxSteps);
            } else if (runCtx.timedOut) {
                timedOut = true;
                error = TimeoutMessage(timeoutMs);
            } else {
                error = raw;
            }
            JS_FreeValue(ctx, evalResult);
        } else {
            JS_FreeValue(ctx, evalResult);

            // 2. Resolve `sort` (works for function declarations and const/let bindings).
            JSValue sortFn = JS_Eval(ctx, "sort", 4, "<lookup>", JS_EVAL_TYPE_GLOBAL);
            if (JS_IsException(sortFn)) {
                JS_FreeValue(ctx, JS_GetException(ctx));
                error = "找不到 sort 函数：请在脚本中定义 function sort(a) { ... }";
                sortFn = JS_UNDEFINED;
            } else if (!JS_IsFunction(ctx, sortFn)) {
                JS_FreeValue(ctx, sortFn);
                sortFn = JS_UNDEFINED;
                error = "全局名称 sort 不是函数：请定义 function sort(a) { ... }";
            }

            // 3. Wrap the recorder in a JS object exposing the array API.
            JSValue arr = JS_UNDEFINED;
            if (error.empty()) {
                arr = JS_NewObjectClass(ctx, static_cast<int>(classId));
                if (JS_IsException(arr)) {
                    const std::string raw = TakeException(ctx);
                    JS_FreeValue(ctx, arr);
                    arr = JS_UNDEFINED;
                    error = raw.empty() ? "无法创建排序数组对象" : raw;
                } else {
                    JS_SetOpaque(arr, &recorder);
                    AddMethod(ctx, arr, "get", JsGet, 1);
                    AddMethod(ctx, arr, "set", JsSet, 2);
                    AddMethod(ctx, arr, "compare", JsCompare, 2);
                    AddMethod(ctx, arr, "CompareValue", JsCompareValue, 2);
                    AddMethod(ctx, arr, "compareValue", JsCompareValue, 2);  // lowercase alias
                    AddMethod(ctx, arr, "swap", JsSwap, 2);

                    JSAtom lengthAtom = JS_NewAtom(ctx, "length");
                    JSCFunctionType getterType{};
                    getterType.getter = JsLengthGetter;
                    JSValue getter = JS_NewCFunction2(ctx, getterType.generic, "length", 0,
                                                      JS_CFUNC_getter, 0);
                    if (!JS_IsException(getter)) {
                        JS_DefinePropertyGetSet(ctx, arr, lengthAtom, getter, JS_UNDEFINED,
                                                JS_PROP_CONFIGURABLE | JS_PROP_ENUMERABLE);
                    } else {
                        JS_FreeValue(ctx, JS_GetException(ctx));
                    }
                    JS_FreeAtom(ctx, lengthAtom);
                }
            }

            // 4. Invoke sort(a).
            if (error.empty() && !JS_IsUndefined(sortFn) && !JS_IsUndefined(arr)) {
                JSValue callResult = JS_Call(ctx, sortFn, JS_UNDEFINED, 1, &arr);
                if (JS_IsException(callResult)) {
                    const std::string raw = TakeException(ctx);
                    if (runCtx.limitHit) {
                        limitHit = true;
                        error = StepLimitMessage(maxSteps);
                    } else if (runCtx.timedOut) {
                        timedOut = true;
                        error = TimeoutMessage(timeoutMs);
                    } else {
                        error = raw.empty() ? "脚本执行失败" : raw;
                    }
                    JS_FreeValue(ctx, callResult);
                } else {
                    JS_FreeValue(ctx, callResult);
                    ok = true;
                }
            }

            if (!JS_IsUndefined(arr)) JS_FreeValue(ctx, arr);
            if (!JS_IsUndefined(sortFn)) JS_FreeValue(ctx, sortFn);
        }
    } catch (const StepLimitError& e) {
        ok = false;
        limitHit = true;
        error = e.what();
    } catch (const std::exception& e) {
        ok = false;
        error = e.what();
    }

    JS_SetInterruptHandler(rt, nullptr, nullptr);
    JS_SetContextOpaque(ctx, nullptr);
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);

    result.ok = ok;
    result.limitHit = limitHit;
    result.timedOut = timedOut;
    result.debugOutput = std::move(debugOutput);
    if (ok) {
        result.steps = std::move(steps);
        result.finalData = std::move(data);
        result.error.clear();
    } else {
        result.error = error.empty() ? "脚本执行失败" : error;
    }
    return result;
}

}  // namespace vs
