// App-layer tests: numeric field editing accepts each configured maximum.
#include <string>

#include "app/field_editor.h"
#include "support/test_harness.h"
#include "ui/core/numeric_ranges.h"

using namespace vs;

namespace {

void TypeText(FieldEditor& editor, int field, const std::wstring& text) {
    editor.Begin(field);
    for (wchar_t ch : text) editor.AppendDigit(ch);
}

int CommitField(FieldEditor& editor, int expectedField) {
    const FieldEditor::CommitResult result = editor.Commit();
    VSTEST_CHECK(result.field == expectedField && result.hasInput);
    return result.value;
}

void TestConfiguredMaximums() {
    VSTEST_SECTION("Numeric fields accept configured maximum values");
    FieldEditor editor;

    const std::wstring maxSpeed = std::to_wstring(ui::numeric::kMaxSpeed);
    TypeText(editor, ui::FieldSpeed, maxSpeed);
    VSTEST_CHECK(editor.Buffer() == maxSpeed);
    editor.AppendDigit(L'9');  // beyond the maximum digit width: ignored
    VSTEST_CHECK(editor.Buffer() == maxSpeed);
    VSTEST_CHECK(CommitField(editor, ui::FieldSpeed) == ui::numeric::kMaxSpeed);

    const std::wstring maxSize = std::to_wstring(kMaxSize);
    TypeText(editor, ui::FieldSize, maxSize);
    VSTEST_CHECK(editor.Buffer() == maxSize);
    VSTEST_CHECK(CommitField(editor, ui::FieldSize) == kMaxSize);

    const std::wstring maxIndex = std::to_wstring(kMaxSize - 1);
    TypeText(editor, ui::FieldL, maxIndex);
    VSTEST_CHECK(editor.Buffer() == maxIndex);
    VSTEST_CHECK(CommitField(editor, ui::FieldL) == kMaxSize - 1);

    TypeText(editor, ui::FieldMaxSteps, L"10000000");
    VSTEST_CHECK(CommitField(editor, ui::FieldMaxSteps) == kMaxScriptMaxSteps);

    TypeText(editor, ui::FieldTimeout, L"600000");
    VSTEST_CHECK(CommitField(editor, ui::FieldTimeout) == kMaxScriptTimeoutMs);

    TypeText(editor, ui::FieldMin, L"999");
    VSTEST_CHECK(CommitField(editor, ui::FieldMin) == kMaxValue);
}

void TestSelectionAndCancel() {
    VSTEST_SECTION("Field editing replaces selected text and cancels cleanly");
    FieldEditor editor;
    editor.SetText(ui::FieldSpeed, L"100");
    editor.Begin(ui::FieldSpeed);
    VSTEST_CHECK(editor.SelectAll());
    editor.AppendDigit(L'5');
    VSTEST_CHECK(editor.Buffer() == L"5");
    editor.Backspace();
    VSTEST_CHECK(editor.Buffer().empty());
    editor.Cancel();
    VSTEST_CHECK(!editor.IsEditing());
}

}  // namespace

VSTEST_SUITE("ui.field_editor", RunUiFieldEditorSuite) {
    TestConfiguredMaximums();
    TestSelectionAndCancel();
}
