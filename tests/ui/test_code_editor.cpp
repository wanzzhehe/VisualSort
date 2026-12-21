// UI module tests: CodeEditor reports user edits through its own OnTextChanged
// callback instead of the controller diffing Text() before / after input.
#include <string>

#include "support/test_harness.h"
#include "ui/editor/code_editor.h"

using namespace vs;
using namespace vs::ui;

namespace {

void TestTextChangedCallback() {
    VSTEST_SECTION("User edits raise OnTextChanged; programmatic SetText does not");
    CodeEditor editor;
    editor.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 400.0f, 300.0f));
    int changes = 0;
    editor.SetOnTextChanged([&] { ++changes; });

    editor.SetText(L"abc");
    VSTEST_CHECK(changes == 0);
    VSTEST_CHECK(editor.Text() == L"abc");

    // Unfocused input is ignored and does not notify.
    editor.CharInput(L'x');
    VSTEST_CHECK(changes == 0);
    VSTEST_CHECK(!editor.KeyDown(VK_BACK, false, false));
    VSTEST_CHECK(editor.Text() == L"abc");
    VSTEST_CHECK(changes == 0);

    // Typing a character notifies once.
    editor.SetFocused(true);
    VSTEST_CHECK(editor.KeyDown(VK_END, false, false));  // caret to end of "abc"
    editor.CharInput(L'd');
    VSTEST_CHECK(editor.Text() == L"abcd");
    VSTEST_CHECK(changes == 1);

    // Backspace mutates and notifies.
    VSTEST_CHECK(editor.KeyDown(VK_BACK, false, false));
    VSTEST_CHECK(editor.Text() == L"abc");
    VSTEST_CHECK(changes == 2);

    // Caret movement is handled but does not notify.
    VSTEST_CHECK(editor.KeyDown(VK_LEFT, false, false));
    VSTEST_CHECK(editor.KeyDown(VK_HOME, false, false));
    VSTEST_CHECK(changes == 2);

    // Newline auto-indent goes through the insert path and notifies.
    VSTEST_CHECK(editor.KeyDown(VK_RETURN, false, false));
    VSTEST_CHECK(editor.Text() == L"\nabc");
    VSTEST_CHECK(changes == 3);

    // Ctrl+A + Delete clears the selection and notifies once.
    VSTEST_CHECK(editor.KeyDown('A', true, false));
    VSTEST_CHECK(editor.KeyDown(VK_DELETE, false, false));
    VSTEST_CHECK(editor.Text().empty());
    VSTEST_CHECK(changes == 4);

    // Undo / redo restore snapshots and notify.
    VSTEST_CHECK(editor.KeyDown('Z', true, false));
    VSTEST_CHECK(editor.Text() == L"\nabc");
    VSTEST_CHECK(changes == 5);
    VSTEST_CHECK(editor.KeyDown('Y', true, false));
    VSTEST_CHECK(editor.Text().empty());
    VSTEST_CHECK(changes == 6);

    // Undo with an empty stack is a no-op without notification.
    editor.SetText(L"fresh");  // clears undo history
    VSTEST_CHECK(changes == 6);
    VSTEST_CHECK(editor.KeyDown('Z', true, false));
    VSTEST_CHECK(editor.Text() == L"fresh");
    VSTEST_CHECK(changes == 6);
}

void TestTabIndentNotifications() {
    VSTEST_SECTION("Tab / Shift+Tab indentation raises OnTextChanged");
    CodeEditor editor;
    editor.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 400.0f, 300.0f));
    editor.SetText(L"x");
    editor.SetFocused(true);
    int changes = 0;
    editor.SetOnTextChanged([&] { ++changes; });

    // Move to the start, insert a tab (two spaces).
    editor.KeyDown(VK_HOME, false, false);
    VSTEST_CHECK(editor.KeyDown(VK_TAB, false, false));
    VSTEST_CHECK(editor.Text() == L"  x");
    VSTEST_CHECK(changes == 1);

    // Shift+Tab removes the indentation again.
    VSTEST_CHECK(editor.KeyDown(VK_TAB, false, true));
    VSTEST_CHECK(editor.Text() == L"x");
    VSTEST_CHECK(changes == 2);

    // Shift+Tab with nothing to outdent does not notify.
    VSTEST_CHECK(editor.KeyDown(VK_TAB, false, true));
    VSTEST_CHECK(changes == 2);
}

}  // namespace

VSTEST_SUITE("ui.code_editor", RunUiCodeEditorSuite) {
    TestTextChangedCallback();
    TestTabIndentNotifications();
}
