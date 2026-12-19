#include "javascript/js_presets.h"

#include <array>
#include <cstddef>

namespace vs {

namespace {

const std::array<JsPreset, 5>& SortPresets() {
    static const std::array<JsPreset, 5> kPresets = {{
        {L"快速排序（Lomuto）", R"JS(// 快速排序 · Lomuto 分区（可自由修改本脚本）
function sort(a) {
  function quick(lo, hi) {
    if (lo >= hi) return;
    let store = lo;
    for (let j = lo; j < hi; j++) {
      if (a.compare(j, hi) <= 0) {
        if (j !== store) a.swap(j, store);
        store++;
      }
    }
    if (store !== hi) a.swap(store, hi);
    quick(lo, store - 1);
    quick(store + 1, hi);
  }

  quick(0, a.length - 1);
}
)JS"},
        {L"冒泡排序", R"JS(// 冒泡排序 · 相邻比较与交换
function sort(a) {
  const n = a.length;
  for (let end = n - 1; end > 0; end--) {
    let swapped = false;
    for (let j = 0; j < end; j++) {
      if (a.compare(j, j + 1) > 0) {
        a.swap(j, j + 1);
        swapped = true;
      }
    }
    if (!swapped) break;
  }
}
)JS"},
        {L"插入排序（CompareValue）", R"JS(// 插入排序 · 用 CompareValue 与 key 比较
function sort(a) {
  for (let i = 1; i < a.length; i++) {
    const key = a.get(i);
    let j = i - 1;
    while (j >= 0) {
      if (a.CompareValue(j, key) <= 0) break;
      a.set(j + 1, a.get(j));
      j--;
    }
    a.set(j + 1, key);
  }
}
)JS"},
        {L"选择排序", R"JS(// 选择排序 · 每轮选出最小值
function sort(a) {
  const n = a.length;
  for (let i = 0; i + 1 < n; i++) {
    let best = i;
    for (let j = i + 1; j < n; j++) {
      if (a.compare(j, best) < 0) best = j;
    }
    if (best !== i) a.swap(i, best);
  }
}
)JS"},
        {L"希尔排序", R"JS(// 希尔排序 · 递减增量分组插入
function sort(a) {
  const n = a.length;
  for (let gap = n >> 1; gap > 0; gap >>= 1) {
    for (let i = gap; i < n; i++) {
      let j = i;
      while (j >= gap) {
        if (a.compare(j - gap, j) <= 0) {
          break;
        }
        a.swap(j - gap, j);
        j -= gap;
      }
    }
  }
}
)JS"},
    }};
    return kPresets;
}

const std::array<JsPreset, 5>& GeneratorPresets() {
    static const std::array<JsPreset, 5> kPresets = {{
        {L"随机整数", R"JS(// 自定义生成器：随机整数
function generate(n, min, max) {
  const out = [];
  const span = max - min + 1;
  for (let i = 0; i < n; i++) {
    const r = Math.random();
    out.push(min + Math.floor(r * span));
  }
  return out;
}
)JS"},
        {L"正弦波", R"JS(// 自定义生成器：正弦波
function generate(n, min, max) {
  const out = [];
  const amp = (max - min) / 2;
  const mid = (max + min) / 2;
  for (let i = 0; i < n; i++) {
    const angle = i * Math.PI * 2 / 16;
    const value = mid + amp * Math.sin(angle);
    out.push(Math.round(value));
  }
  return out;
}
)JS"},
        {L"阶梯递增", R"JS(// 自定义生成器：阶梯递增
function generate(n, min, max) {
  const out = [];
  const steps = 8;
  for (let i = 0; i < n; i++) {
    const k = Math.floor(i * steps / n);
    const t = k / (steps - 1);
    out.push(Math.round(min + (max - min) * t));
  }
  return out;
}
)JS"},
        {L"双峰分布", R"JS(// 自定义生成器：双峰分布
function generate(n, min, max) {
  const out = [];
  const span = max - min;
  for (let i = 0; i < n; i++) {
    const peak = (i % 2 === 0) ? 0.3 : 0.7;
    const jitter = (Math.random() - 0.5) * 0.2;
    let t = peak + jitter;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    out.push(Math.round(min + span * t));
  }
  return out;
}
)JS"},
        {L"读取外部文件", R"JS(// 从外部文本文件读取数据
// 支持每行一个，或用逗号/空格分隔
function generate(n, min, max) {
  const text = readFile("numbers.txt");
  const parts = text.split(/[\s,;]+/);
  const out = [];
  for (let i = 0; i < parts.length; i++) {
    if (parts[i] === "") continue;
    out.push(Number(parts[i]));
    if (out.length >= n) break;
  }
  // 若文件中的数字不足 n 个，则重复已有数据
  const values = [];
  for (let i = 0; i < n; i++) {
    const k = i < out.length ? i : 0;
    values.push(out.length > 0 ? out[k] : min);
  }
  return values;
}
)JS"},
    }};
    return kPresets;
}

}  // namespace

int JsSortPresetCount() {
    return static_cast<int>(SortPresets().size());
}

const JsPreset& GetJsSortPreset(int index) {
    static const JsPreset kFallback = {L"自定义脚本", "function sort(a) {\n}\n"};
    const auto& presets = SortPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return kFallback;
    return presets[static_cast<std::size_t>(index)];
}

int JsGeneratorPresetCount() {
    return static_cast<int>(GeneratorPresets().size());
}

const JsPreset& GetJsGeneratorPreset(int index) {
    static const JsPreset kFallback = {L"自定义生成器", "function generate(n, min, max) {\n}\n"};
    const auto& presets = GeneratorPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return kFallback;
    return presets[static_cast<std::size_t>(index)];
}

}  // namespace vs
