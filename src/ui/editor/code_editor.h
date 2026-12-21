#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ui/core/ui_component.h"

namespace vs::ui {

// A compact, custom-drawn code editor used for the QuickJS script panel.
// It supports caret navigation, selection (mouse + Shift + Ctrl+A), clipboard,
// undo/redo, auto-indent, wheel scrolling and lightweight JS syntax colouring.
class CodeEditor : public UiComponent {
public:
    using ChangeCallback = std::function<void()>;

    CodeEditor();

    // Programmatic replacement (preset, import, external reload): resets undo
    // history and caret, and does NOT raise OnTextChanged.
    void SetText(const std::wstring& text);
    std::wstring Text() const;

    // Raised whenever a user edit (typing, paste/cut, backspace/delete, undo /
    // redo, auto-indent) changed the text. The owner no longer has to diff
    // Text() before / after forwarding input.
    void SetOnTextChanged(ChangeCallback callback) { onTextChanged_ = std::move(callback); }

    void SetBounds(const Gdiplus::RectF& bounds) override;

    void SetCharWidth(float charWidth);
    float CharWidth() const { return charWidth_; }
    float LineHeight() const { return lineHeight_; }

    void SetFocused(bool focused);
    bool Focused() const { return focused_; }
    bool IsDragging() const { return dragging_; }

    void SetErrorLine(int oneBasedLine);
    void ClearErrorLine();
    int ErrorLine() const { return errorLine_; }

    void MouseDown(float x, float y, bool shift);
    void MouseMove(float x, float y);
    void MouseUp();
    void Wheel(int delta, bool horizontal);
    bool KeyDown(WPARAM key, bool ctrl, bool shift);
    void CharInput(wchar_t ch);

    void Render(const UiRenderContext& ctx) const override;

    int LineCount() const { return static_cast<int>(lines_.size()); }
    int FirstVisibleLine() const { return firstLine_; }

private:
    struct Pos {
        int line = 0;
        int col = 0;
        bool operator==(const Pos& other) const { return line == other.line && col == other.col; }
        bool operator!=(const Pos& other) const { return !(*this == other); }
    };
    struct Snapshot {
        std::vector<std::wstring> lines;
        Pos caret;
        Pos anchor;
    };
    enum class TokenKind { Plain, Keyword, Builtin, Function, Number, String, Comment };
    struct Token {
        std::size_t start = 0;
        std::size_t len = 0;
        TokenKind kind = TokenKind::Plain;
    };

    static constexpr float kGutterWidth = 36.0f;
    static constexpr float kPadX = 9.0f;
    static constexpr float kPadY = 10.0f;
    static constexpr float kLineHeight = 20.0f;

    bool HasSelection() const { return anchor_ != caret_; }
    void GetSelection(Pos& start, Pos& end) const;
    Pos EndPos() const;
    void EnsureCaretVisible();
    void ClampScroll();
    int VisibleLineCount() const;
    int LineAtY(float y) const;
    Pos HitPos(float x, float y) const;
    float PrefixWidth(int line, int col) const;
    float CharCellWidth(wchar_t ch) const;
    float MaxLineWidth() const;

    void PushUndo();
    void RestoreSnapshot(const Snapshot& snapshot);
    void Undo();
    void Redo();
    void DeleteSelectionRaw();
    void ReplaceSelectionRaw(const std::wstring& text);
    void InsertText(const std::wstring& text);
    void Backspace();
    void DeleteForward();
    void InsertNewline();
    void InsertTab(bool outdent);
    void CopySelection() const;
    void CutSelection();
    void PasteClipboard();
    void MoveHorizontal(int direction, bool extend);
    void MoveVertical(int direction, bool extend);
    void MoveHome(bool extend, bool toFileStart);
    void MoveEnd(bool extend, bool toFileEnd);
    void MovePage(int pages, bool extend);

    std::vector<Token> TokenizeLine(const std::wstring& line, bool& inBlockComment) const;
    std::vector<unsigned char> ComputeBlockCommentStates(int upToLine) const;
    void RenderInternal(Gdiplus::Graphics& g, const Fonts& fonts, bool caretVisible) const;
    void NotifyTextChanged();

    std::vector<std::wstring> lines_;
    Pos caret_;
    Pos anchor_;
    std::vector<Snapshot> undoStack_;
    std::vector<Snapshot> redoStack_;

    float charWidth_ = 7.2f;
    float lineHeight_ = kLineHeight;
    int firstLine_ = 0;
    float scrollX_ = 0.0f;
    int errorLine_ = -1;  // 1-based, -1 = none
    bool focused_ = false;
    bool dragging_ = false;
    bool gutterDrag_ = false;
    ChangeCallback onTextChanged_;
};

}  // namespace vs::ui
