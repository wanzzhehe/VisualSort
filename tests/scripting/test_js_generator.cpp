// Scripting module tests: QuickJS custom data generators, validation and external files.
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "common/text_file.h"
#include "javascript/js_generator.h"
#include "javascript/js_presets.h"
#include "support/test_harness.h"

using namespace vs;

namespace {

std::filesystem::path MakeTempDir() {
    std::filesystem::path dir = std::filesystem::temp_directory_path() / L"visualsort_generator_tests";
    std::filesystem::create_directories(dir);
    return dir;
}

void WriteSampleFile(const std::filesystem::path& path, const std::string& utf8) {
    std::wstring error;
    const bool ok = WriteTextFileUtf8(path.wstring(), utf8, error);
    VSTEST_CHECK_MSG(ok, "failed to prepare test file");
}

void TestGeneratorPresets() {
    VSTEST_SECTION("All generator presets over sizes and value ranges");
    const auto dir = MakeTempDir();
    // The "读取外部文件" preset reads numbers.txt relative to the imported script's directory.
    WriteSampleFile(dir / L"numbers.txt", "42, 7, 100, 55, 300, 12, 88, 64\n");

    VSTEST_CHECK(JsGeneratorPresetCount() == 5);
    for (int p = 0; p < JsGeneratorPresetCount(); ++p) {
        const JsPreset& preset = GetJsGeneratorPreset(p);
        for (int n : {8, 48, 200, 1000}) {
            for (auto [lo, hi] : {std::pair<int, int>{1, 999}, std::pair<int, int>{10, 20}}) {
                const GeneratorResult r = RunJavaScriptGenerator(preset.code, n, lo, hi, dir.wstring());
                VSTEST_CHECK_MSG(r.ok, "preset " << p << " n=" << n << ": " << r.error);
                if (!r.ok) continue;
                VSTEST_CHECK(static_cast<int>(r.data.size()) == n);
                bool inRange = true;
                for (int v : r.data) inRange = inRange && v >= lo && v <= hi;
                VSTEST_CHECK(inRange);
            }
        }
    }

    // Explicit check of the external-file preset with known contents.
    const GeneratorResult r = RunJavaScriptGenerator(GetJsGeneratorPreset(4).code, 8, 1, 999, dir.wstring());
    VSTEST_CHECK_MSG(r.ok, r.error);
    if (r.ok) {
        VSTEST_CHECK((r.data == std::vector<int>{42, 7, 100, 55, 300, 12, 88, 64}));
    }
}

void TestGeneratorValidation() {
    VSTEST_SECTION("Rounded / clamped values, fractional comparisons and return-value validation");
    const std::string coercion = R"JS(
        function generate(n, min, max) {
          const out = [min - 5.2, min - 0.4, (min + max) / 2.6, max + 0.6, max + 50];
          while (out.length < n) out.push(min);
          return out.slice(0, n);
        }
    )JS";
    const GeneratorResult r = RunJavaScriptGenerator(coercion, 10, 10, 20);
    VSTEST_CHECK_MSG(r.ok, r.error);
    if (r.ok) {
        const std::vector<int> expected = {10, 10, 12, 20, 20, 10, 10, 10, 10, 10};
        VSTEST_CHECK(r.data == expected);
    }

    // Global lexical binding (const generate = ...) is resolved as well.
    const std::string arrow = R"JS(
        const generate = (n, min, max) => Array.from({ length: n }, (_, i) => min + i);
    )JS";
    const GeneratorResult arrowResult = RunJavaScriptGenerator(arrow, 8, 5, 100);
    VSTEST_CHECK_MSG(arrowResult.ok, arrowResult.error);
    if (arrowResult.ok) {
        VSTEST_CHECK((arrowResult.data == std::vector<int>{5, 6, 7, 8, 9, 10, 11, 12}));
    }

    const std::string debugScript = R"JS(
        function generate(n, min, max) {
          Debug.Print('gen', n, min, max);
          return Array(n).fill(min);
        }
    )JS";
    const GeneratorResult debugResult = RunJavaScriptGenerator(debugScript, 8, 3, 9);
    VSTEST_CHECK_MSG(debugResult.ok, debugResult.error);
    if (debugResult.ok) {
        VSTEST_CHECK(debugResult.debugOutput.size() == 1);
        if (debugResult.debugOutput.size() == 1) VSTEST_CHECK(debugResult.debugOutput[0] == "gen 8 3 9");
    }
}

void TestExternalFiles() {
    VSTEST_SECTION("readFile external data file and relative path resolution");
    const auto dir = MakeTempDir();
    std::filesystem::create_directories(dir / L"sub");
    WriteSampleFile(dir / L"sub" / L"values.txt", "5\n12\n 9 \n");

    const std::string script = R"JS(
        function generate(n, min, max) {
          const text = readFile("sub/values.txt");
          const parts = text.trim().split(/\s+/);
          const out = [];
          for (let i = 0; i < n; i++) out.push(Number(parts[i % parts.length]));
          return out;
        }
    )JS";
    const GeneratorResult r = RunJavaScriptGenerator(script, 7, 1, 999, dir.wstring());
    VSTEST_CHECK_MSG(r.ok, r.error);
    if (r.ok) {
        VSTEST_CHECK((r.data == std::vector<int>{5, 12, 9, 5, 12, 9, 5}));
    }

    const std::string missingScript = R"JS(
        function generate(n, min, max) {
          const text = readFile("does_not_exist.txt");
          return [1];
        }
    )JS";
    const GeneratorResult missing = RunJavaScriptGenerator(missingScript, 8, 1, 999, dir.wstring());
    VSTEST_CHECK(!missing.ok);
    VSTEST_CHECK(missing.error.find("readFile") != std::string::npos);
    VSTEST_CHECK(missing.error.find("does_not_exist.txt") != std::string::npos);

    // Relative path against an empty base directory resolves from the working directory.
    WriteSampleFile(dir / L"cwd_sample.txt", "77\n");
    const std::string cwdScript = R"JS(
        function generate(n, min, max) {
          const text = readFile("cwd_sample.txt");
          return Array(n).fill(Number(text.trim()));
        }
    )JS";
    const GeneratorResult cwdRun = RunJavaScriptGenerator(cwdScript, 8, 1, 999, dir.wstring());
    VSTEST_CHECK_MSG(cwdRun.ok, cwdRun.error);
    if (cwdRun.ok) VSTEST_CHECK(cwdRun.data[0] == 77);

    // Case-insensitive extension helper used by the import dialog / drag-and-drop.
    VSTEST_CHECK(HasExtension(L"C:\\x\\Gen.JS", L".js"));
    VSTEST_CHECK(!HasExtension(L"C:\\x\\gen.txt", L".js"));
    VSTEST_CHECK(FileNameOf(L"C:\\x\\y\\gen.js") == L"gen.js");
    VSTEST_CHECK(DirectoryOf(L"C:\\x\\y\\gen.js") == L"C:\\x\\y");
}

void TestGeneratorLimits() {
    VSTEST_SECTION("Generator syntax, runtime, validation and timeout errors");
    const std::string bad = "function generate(n, min, max) { return 1; }";
    auto nonArray = RunJavaScriptGenerator(bad, 8, 1, 10);
    VSTEST_CHECK(!nonArray.ok);
    VSTEST_CHECK(nonArray.error.find("数组") != std::string::npos);

    auto wrongLength = RunJavaScriptGenerator("function generate(n, min, max) { return [1, 2]; }", 8, 1, 10);
    VSTEST_CHECK(!wrongLength.ok);
    VSTEST_CHECK(wrongLength.error.find("长度") != std::string::npos);

    auto nanItem = RunJavaScriptGenerator(
        "function generate(n, min, max) { const a = [1, 0 / 0]; while (a.length < n) a.push(1); return a; }",
        8, 1, 10);
    VSTEST_CHECK(!nanItem.ok);
    VSTEST_CHECK(nanItem.error.find("有限数字") != std::string::npos);

    auto missing = RunJavaScriptGenerator("function something(n, min, max) { return []; }", 8, 1, 10);
    VSTEST_CHECK(!missing.ok);
    VSTEST_CHECK(missing.error.find("generate") != std::string::npos);

    auto notFunction = RunJavaScriptGenerator("const generate = 5;", 8, 1, 10);
    VSTEST_CHECK(!notFunction.ok);
    VSTEST_CHECK(notFunction.error.find("generate") != std::string::npos);

    auto runtime = RunJavaScriptGenerator(
        "function generate(n, min, max) { return helperThatDoesNotExist(); }", 8, 1, 10);
    VSTEST_CHECK(!runtime.ok);
    VSTEST_CHECK(runtime.error.find("helperThatDoesNotExist") != std::string::npos);

    auto syntax = RunJavaScriptGenerator("function generate(n, min, max) { let x = ; }", 8, 1, 10);
    VSTEST_CHECK(!syntax.ok);
    VSTEST_CHECK(syntax.error.find("<generator>:1") != std::string::npos);

    auto badCount = RunJavaScriptGenerator("function generate(n, min, max) { return []; }", 0, 1, 10);
    VSTEST_CHECK(!badCount.ok);

    const auto t0 = std::chrono::steady_clock::now();
    auto timeout = RunJavaScriptGenerator("function generate(n, min, max) { while (true) {} }", 8, 1, 10,
                                          L"", 220);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - t0)
                               .count();
    VSTEST_CHECK(!timeout.ok);
    VSTEST_CHECK(timeout.timedOut);
    VSTEST_CHECK(timeout.error.find("超时") != std::string::npos);
    VSTEST_CHECK(elapsedMs < 1500);
}

}  // namespace

VSTEST_SUITE("scripting.js_generator", RunScriptingJsGeneratorSuite) {
    TestGeneratorPresets();
    TestGeneratorValidation();
    TestExternalFiles();
    TestGeneratorLimits();
}
