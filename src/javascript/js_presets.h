#pragma once

namespace vs {

struct JsPreset {
    const wchar_t* name;
    const char* code;  // UTF-8 source
};

// Built-in custom sorting algorithm presets: function sort(a) { ... }
int JsSortPresetCount();
const JsPreset& GetJsSortPreset(int index);

// Built-in custom data generator presets: function generate(n, min, max) { ... }
int JsGeneratorPresetCount();
const JsPreset& GetJsGeneratorPreset(int index);

}  // namespace vs
