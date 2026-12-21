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

void TestWheelScrollSurvivesPerFrameSetBounds() {
    VSTEST_SECTION("Wheel scrolling is preserved when bounds are refreshed every frame");
    CodeEditor editor;
    const Gdiplus::RectF bounds(0.0f, 0.0f, 400.0f, 140.0f);  // 6 visible lines
    editor.SetBounds(bounds);

    std::wstring text;
    for (int i = 0; i < 30; ++i) {
        if (i > 0) text += L'\n';
        text += L"line " + std::to_wstring(i);
    }
    editor.SetText(text);
    editor.SetFocused(true);
    VSTEST_CHECK(editor.FirstVisibleLine() == 0);

    // Scroll down three lines; the view must stay there even though panels
    // call SetBounds() again on every frame.
    editor.Wheel(-120, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 3);
    editor.SetBounds(bounds);
    VSTEST_CHECK(editor.FirstVisibleLine() == 3);
    editor.Wheel(-240, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 9);
    editor.SetBounds(bounds);
    VSTEST_CHECK(editor.FirstVisibleLine() == 9);

    // Scrolling back up works and clamps at the top.
    editor.Wheel(120, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 6);
    editor.Wheel(1200, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 0);

    // A real bounds change still re-clamps the view (the caret at line 0 is
    // brought back into view instead of leaving the old scroll offset).
    editor.Wheel(-12000, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 30 - 6);
    editor.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 400.0f, 700.0f));  // 34 visible lines
    VSTEST_CHECK(editor.FirstVisibleLine() == 0);
    // With the taller view the whole 30-line text fits, so wheel cannot scroll.
    editor.Wheel(-120, false);
    VSTEST_CHECK(editor.FirstVisibleLine() == 0);
}

void TestDoubleClickWordSelection() {
    VSTEST_SECTION("Double click selects the word under the pointer or the gutter line");
    CodeEditor editor;
    editor.SetBounds(Gdiplus::RectF(0.0f, 0.0f, 400.0f, 200.0f));
    editor.SetCharWidth(10.0f);
    editor.SetFocused(true);
    const float textX = 36.0f + 9.0f;  // gutter width + horizontal padding
    const float lineY = 10.0f + 5.0f;  // top padding + half a line
    auto clickChar = [&](int index) {
        editor.MouseDoubleClick(textX + static_cast<float>(index) * 10.0f + 5.0f, lineY);
    };

    editor.SetText(L"let foo_bar = 42;");
    clickChar(5);  // inside foo_bar
    editor.CharInput(L'X');
    VSTEST_CHECK(editor.Text() == L"let X = 42;");

    editor.SetText(L"let foo_bar = 42;");
    clickChar(14);  // inside the number 42
    editor.CharInput(L'9');
    VSTEST_CHECK(editor.Text() == L"let foo_bar = 9;");

    editor.SetText(L"let foo_bar = 42;");
    clickChar(12);  // on the '=' punctuation: selects only that character
    editor.CharInput(L'!');
    VSTEST_CHECK(editor.Text() == L"let foo_bar ! 42;");

    // Non-ASCII word characters (CJK) are selected as one word.
    editor.SetText(L"const 名称 = 1;");
    editor.MouseDoubleClick(textX + 6.0f * 10.0f + 10.0f, lineY);
    editor.CharInput(L'x');
    VSTEST_CHECK(editor.Text() == L"const x = 1;");

    // Clicking past the end of the line leaves no selection.
    editor.SetText(L"short");
    editor.MouseDoubleClick(textX + 200.0f, lineY);
    editor.CharInput(L'!');
    VSTEST_CHECK(editor.Text() == L"short!");

    // Double-clicking the line-number gutter selects the whole line.
    editor.SetText(L"first line\nsecond line");
    editor.MouseDoubleClick(10.0f, lineY);
    editor.CharInput(L'X');
    VSTEST_CHECK(editor.Text() == L"X\nsecond line");

    // Dragging after a double click extends the selection from the word start.
    editor.SetText(L"foo bar");
    clickChar(1);
    editor.MouseMove(textX + 6.0f * 10.0f + 5.0f, lineY);
    editor.CharInput(L'Y');
    VSTEST_CHECK(editor.Text() == L"Y");

    // Double-clicking outside the editor bounds is ignored (no selection; text
    // is inserted at the unchanged caret position 0).
    editor.SetText(L"outside");
    editor.MouseDoubleClick(-5.0f, lineY);
    editor.CharInput(L'!');
    VSTEST_CHECK(editor.Text() == L"!outside");
}

}  // namespace

VSTEST_SUITE("ui.code_editor", RunUiCodeEditorSuite) {
    TestTextChangedCallback();
    TestTabIndentNotifications();
    TestWheelScrollSurvivesPerFrameSetBounds();
    TestDoubleClickWordSelection();
}
