#include "ui/editor/code_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwctype>

#include "ui/core/theme.h"

namespace vs::ui {

namespace {

std::wstring NormalizeNewlines(const std::wstring& text) {
    std::wstring out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const wchar_t ch = text[i];
        if (ch == L'\r') {
            if (i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            out.push_back(L'\n');
        } else if (ch != L'\0') {
            out.push_back(ch);
        }
    }
    return out;
}

bool IsIdentStart(wchar_t ch) {
    return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || ch == L'_' || ch == L'$';
}

bool IsIdentPart(wchar_t ch) {
    return IsIdentStart(ch) || (ch >= L'0' && ch <= L'9');
}

// Word characters for double-click selection: identifiers, digits and
// non-ASCII text (e.g. CJK comments).
bool IsWordChar(wchar_t ch) {
    return IsIdentPart(ch) || ch >= 0x80;
}

bool IsKeyword(const std::wstring& word) {
    static const wchar_t* kKeywords[] = {
        L"function", L"return", L"if", L"else", L"for", L"while", L"do", L"let", L"const",
        L"var", L"break", L"continue", L"new", L"typeof", L"in", L"of", L"switch", L"case",
        L"default", L"true", L"false", L"null", L"undefined", L"throw", L"try", L"catch",
        L"finally", L"delete", L"instanceof", L"void", L"this", L"class", L"extends"
    };
    for (const wchar_t* kw : kKeywords) {
        if (word == kw) return true;
    }
    return false;
}

bool IsBuiltin(const std::wstring& word) {
    static const wchar_t* kBuiltins[] = {
        L"a", L"get", L"set", L"compare", L"swap", L"markSorted", L"Math", L"Array",
        L"Number", L"String", L"Boolean", L"parseInt", L"parseFloat", L"isNaN"
    };
    for (const wchar_t* b : kBuiltins) {
        if (word == b) return true;
    }
    return false;
}

}  // namespace

Gdiplus::Color CodeEditor::TokenColor(TokenKind kind) {
    switch (kind) {
        case TokenKind::Plain:    return Rgb(0xDCE6F7);
        case TokenKind::Keyword:  return Rgb(0xC792EA);
        case TokenKind::Builtin:  return Rgb(0x5FD8F7);
        case TokenKind::Function: return Rgb(0x82AAFF);
        case TokenKind::Number:   return Rgb(0xF5C26B);
        case TokenKind::String:   return Rgb(0x9BE28B);
        case TokenKind::Comment:  return Rgb(0x60749A);
    }
    return Rgb(0xDCE6F7);
}

CodeEditor::CodeEditor() : lines_{L""} {}

void CodeEditor::NotifyTextChanged() {
    if (onTextChanged_) onTextChanged_();
}

void CodeEditor::SetText(const std::wstring& text) {
    lines_.clear();
    const std::wstring normalized = NormalizeNewlines(text);
    std::size_t start = 0;
    while (true) {
        const std::size_t nl = normalized.find(L'\n', start);
        if (nl == std::wstring::npos) {
            lines_.push_back(normalized.substr(start));
            break;
        }
        lines_.push_back(normalized.substr(start, nl - start));
        start = nl + 1;
    }
    if (lines_.empty()) lines_.push_back(L"");
    // Start at the top of the script so the first lines (and its signature) are visible.
    caret_ = Pos{0, 0};
    anchor_ = caret_;
    undoStack_.clear();
    redoStack_.clear();
    errorLine_ = -1;
    firstLine_ = 0;
    scrollX_ = 0.0f;
    dragging_ = false;
    gutterDrag_ = false;
    EnsureCaretVisible();
}

std::wstring CodeEditor::Text() const {
    std::wstring result;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (i > 0) result.push_back(L'\n');
        result += lines_[i];
    }
    return result;
}

void CodeEditor::SetBounds(const Gdiplus::RectF& bounds) {
    // Panels refresh widget bounds every frame; only re-run the caret/scroll
    // clamp when the rectangle actually changed so a scrolled view is kept.
    if (bounds_.X == bounds.X && bounds_.Y == bounds.Y && bounds_.Width == bounds.Width &&
        bounds_.Height == bounds.Height) {
        return;
    }
    UiComponent::SetBounds(bounds);
    EnsureCaretVisible();
}

void CodeEditor::SetCharWidth(float charWidth) {
    charWidth_ = std::max(4.0f, charWidth);
}

void CodeEditor::SetFocused(bool focused) {
    focused_ = focused;
    if (focused) EnsureCaretVisible();
}

void CodeEditor::SetErrorLine(int oneBasedLine) {
    errorLine_ = oneBasedLine;
    if (errorLine_ > 0) {
        const int visible = VisibleLineCount();
        const int target = errorLine_ - 1 - std::max(1, visible / 3);
        const int maxFirst = std::max(0, static_cast<int>(lines_.size()) - visible);
        firstLine_ = std::clamp(target, 0, maxFirst);
        scrollX_ = 0.0f;
        dragging_ = false;
    }
}

void CodeEditor::ClearErrorLine() {
    errorLine_ = -1;
}

CodeEditor::Pos CodeEditor::EndPos() const {
    return Pos{static_cast<int>(lines_.size()) - 1, static_cast<int>(lines_.back().size())};
}

void CodeEditor::GetSelection(Pos& start, Pos& end) const {
    if (caret_ == anchor_) {
        start = end = caret_;
    } else {
        const bool caretFirst = (caret_.line < anchor_.line) ||
                                (caret_.line == anchor_.line && caret_.col < anchor_.col);
        start = caretFirst ? caret_ : anchor_;
        end = caretFirst ? anchor_ : caret_;
    }
}

int CodeEditor::VisibleLineCount() const {
    const float usable = bounds_.Height - 2.0f * kPadY;
    return std::max(1, static_cast<int>(std::floor(usable / kLineHeight)));
}

void CodeEditor::ClampScroll() {
    const int visible = VisibleLineCount();
    const int maxFirst = std::max(0, static_cast<int>(lines_.size()) - visible);
    firstLine_ = std::clamp(firstLine_, 0, maxFirst);
    const float viewWidth = std::max(10.0f, bounds_.Width - kGutterWidth - 2.0f * kPadX);
    const float maxScroll = std::max(0.0f, MaxLineWidth() - viewWidth + 24.0f);
    scrollX_ = std::clamp(scrollX_, 0.0f, maxScroll);
}

void CodeEditor::EnsureCaretVisible() {
    if (lines_.empty()) lines_.push_back(L"");
    caret_.line = std::clamp(caret_.line, 0, static_cast<int>(lines_.size()) - 1);
    caret_.col = std::clamp(caret_.col, 0, static_cast<int>(lines_[static_cast<std::size_t>(caret_.line)].size()));
    anchor_.line = std::clamp(anchor_.line, 0, static_cast<int>(lines_.size()) - 1);
    anchor_.col = std::clamp(anchor_.col, 0, static_cast<int>(lines_[static_cast<std::size_t>(anchor_.line)].size()));

    const int visible = VisibleLineCount();
    if (caret_.line < firstLine_) firstLine_ = caret_.line;
    if (caret_.line >= firstLine_ + visible) firstLine_ = caret_.line - visible + 1;

    const float caretX = PrefixWidth(caret_.line, caret_.col);
    const float viewWidth = std::max(10.0f, bounds_.Width - kGutterWidth - 2.0f * kPadX);
    if (caretX - scrollX_ > viewWidth) scrollX_ = caretX - viewWidth + 20.0f;
    if (caretX - scrollX_ < 0.0f) scrollX_ = std::max(0.0f, caretX - 20.0f);
    ClampScroll();
}

float CodeEditor::CharCellWidth(wchar_t ch) const {
    // CJK ideographs, kana and full-width forms occupy roughly two cells in Consolas' fallback.
    if (ch >= 0x2E80) return charWidth_ * 2.0f;
    return charWidth_;
}

float CodeEditor::PrefixWidth(int line, int col) const {
    if (line < 0 || line >= static_cast<int>(lines_.size())) return 0.0f;
    const std::wstring& text = lines_[static_cast<std::size_t>(line)];
    float w = 0.0f;
    const int limit = std::min(col, static_cast<int>(text.size()));
    for (int i = 0; i < limit; ++i) w += CharCellWidth(text[static_cast<std::size_t>(i)]);
    return w;
}

float CodeEditor::MaxLineWidth() const {
    float maxWidth = 0.0f;
    for (const std::wstring& line : lines_) {
        float w = 0.0f;
        for (wchar_t ch : line) w += CharCellWidth(ch);
        maxWidth = std::max(maxWidth, w);
    }
    return maxWidth;
}

int CodeEditor::LineAtY(float y) const {
    const int raw = firstLine_ + static_cast<int>(std::floor((y - (bounds_.Y + kPadY)) / kLineHeight));
    return std::clamp(raw, 0, static_cast<int>(lines_.size()) - 1);
}

CodeEditor::Pos CodeEditor::HitPos(float x, float y) const {
    const int line = LineAtY(y);
    const std::wstring& text = lines_[static_cast<std::size_t>(line)];
    const float textX = bounds_.X + kGutterWidth + kPadX - scrollX_;
    const float target = x - textX;
    if (target <= 0.0f) return Pos{line, 0};
    float acc = 0.0f;
    for (int i = 0; i < static_cast<int>(text.size()); ++i) {
        const float w = CharCellWidth(text[static_cast<std::size_t>(i)]);
        if (target < acc + w * 0.5f) return Pos{line, i};
        acc += w;
    }
    return Pos{line, static_cast<int>(text.size())};
}

// ---------------------------------------------------------------------------
// Mouse / wheel
// ---------------------------------------------------------------------------

void CodeEditor::MouseDown(float x, float y, bool shift) {
    if (!bounds_.Contains(x, y)) return;
    dragging_ = true;
    const int codeLeft = static_cast<int>(bounds_.X + kGutterWidth);
    if (x < static_cast<float>(codeLeft)) {
        gutterDrag_ = true;
        const int line = LineAtY(y);
        if (!shift) anchor_ = Pos{line, 0};
        caret_ = Pos{line, static_cast<int>(lines_[static_cast<std::size_t>(line)].size())};
    } else {
        gutterDrag_ = false;
        const Pos p = HitPos(x, y);
        if (!shift) anchor_ = p;
        caret_ = p;
    }
    EnsureCaretVisible();
}

void CodeEditor::MouseDoubleClick(float x, float y) {
    if (!bounds_.Contains(x, y)) return;
    dragging_ = true;
    const int codeLeft = static_cast<int>(bounds_.X + kGutterWidth);
    if (x < static_cast<float>(codeLeft)) {
        // Double-clicking the gutter selects the whole line.
        gutterDrag_ = true;
        const int line = LineAtY(y);
        anchor_ = Pos{line, 0};
        caret_ = Pos{line, static_cast<int>(lines_[static_cast<std::size_t>(line)].size())};
        EnsureCaretVisible();
        return;
    }
    gutterDrag_ = false;
    const int line = LineAtY(y);
    const std::wstring& text = lines_[static_cast<std::size_t>(line)];
    const float textX = bounds_.X + kGutterWidth + kPadX - scrollX_;
    int hit = -1;
    float acc = 0.0f;
    for (int i = 0; i < static_cast<int>(text.size()); ++i) {
        const float w = CharCellWidth(text[static_cast<std::size_t>(i)]);
        if (x - textX < acc + w) {
            hit = i;
            break;
        }
        acc += w;
    }
    if (hit < 0) {
        // Clicked past the end of the line: just move the caret there.
        anchor_ = caret_ = Pos{line, static_cast<int>(text.size())};
        EnsureCaretVisible();
        return;
    }
    int start = hit;
    int end = hit + 1;
    if (IsWordChar(text[static_cast<std::size_t>(hit)])) {
        while (start > 0 && IsWordChar(text[static_cast<std::size_t>(start - 1)])) --start;
        while (end < static_cast<int>(text.size()) && IsWordChar(text[static_cast<std::size_t>(end)])) ++end;
    }
    anchor_ = Pos{line, start};
    caret_ = Pos{line, end};
    EnsureCaretVisible();
}

void CodeEditor::MouseMove(float x, float y) {
    if (!dragging_) return;
    if (gutterDrag_) {
        const int line = LineAtY(y);
        if (line >= anchor_.line) {
            caret_ = Pos{line, static_cast<int>(lines_[static_cast<std::size_t>(line)].size())};
        } else {
            caret_ = Pos{line, 0};
        }
    } else {
        caret_ = HitPos(x, y);
    }
    EnsureCaretVisible();
}

void CodeEditor::MouseUp() {
    dragging_ = false;
    gutterDrag_ = false;
}

void CodeEditor::Wheel(int delta, bool horizontal) {
    const float notches = static_cast<float>(delta) / 120.0f;
    if (horizontal) {
        scrollX_ -= notches * charWidth_ * 8.0f;
    } else {
        firstLine_ -= static_cast<int>(std::lround(notches * 3.0f));
    }
    ClampScroll();
}

// ---------------------------------------------------------------------------
// Editing helpers
// ---------------------------------------------------------------------------

void CodeEditor::PushUndo() {
    if (undoStack_.size() >= 200) undoStack_.erase(undoStack_.begin());
    undoStack_.push_back(Snapshot{lines_, caret_, anchor_});
    redoStack_.clear();
}

void CodeEditor::RestoreSnapshot(const Snapshot& snapshot) {
    lines_ = snapshot.lines;
    if (lines_.empty()) lines_.push_back(L"");
    caret_ = snapshot.caret;
    anchor_ = snapshot.anchor;
    errorLine_ = -1;
    dragging_ = false;
    gutterDrag_ = false;
    EnsureCaretVisible();
}

void CodeEditor::Undo() {
    if (undoStack_.empty()) return;
    Snapshot current{lines_, caret_, anchor_};
    Snapshot previous = std::move(undoStack_.back());
    undoStack_.pop_back();
    redoStack_.push_back(std::move(current));
    RestoreSnapshot(previous);
    NotifyTextChanged();
}

void CodeEditor::Redo() {
    if (redoStack_.empty()) return;
    Snapshot current{lines_, caret_, anchor_};
    Snapshot next = std::move(redoStack_.back());
    redoStack_.pop_back();
    undoStack_.push_back(std::move(current));
    RestoreSnapshot(next);
    NotifyTextChanged();
}

void CodeEditor::DeleteSelectionRaw() {
    if (!HasSelection()) return;
    Pos start, end;
    GetSelection(start, end);
    if (start.line == end.line) {
        lines_[static_cast<std::size_t>(start.line)].erase(static_cast<std::size_t>(start.col),
                                                     static_cast<std::size_t>(end.col - start.col));
    } else {
        const std::wstring prefix = lines_[static_cast<std::size_t>(start.line)].substr(0, static_cast<std::size_t>(start.col));
        const std::wstring suffix = lines_[static_cast<std::size_t>(end.line)].substr(static_cast<std::size_t>(end.col));
        lines_[static_cast<std::size_t>(start.line)] = prefix + suffix;
        lines_.erase(lines_.begin() + start.line + 1, lines_.begin() + end.line + 1);
    }
    caret_ = anchor_ = start;
}

void CodeEditor::ReplaceSelectionRaw(const std::wstring& rawText) {
    const std::wstring text = NormalizeNewlines(rawText);
    if (HasSelection()) DeleteSelectionRaw();

    std::vector<std::wstring> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t nl = text.find(L'\n', start);
        if (nl == std::wstring::npos) {
            parts.push_back(text.substr(start));
            break;
        }
        parts.push_back(text.substr(start, nl - start));
        start = nl + 1;
    }
    if (parts.empty()) parts.push_back(L"");

    std::wstring& currentLine = lines_[static_cast<std::size_t>(caret_.line)];
    const std::wstring prefix = currentLine.substr(0, static_cast<std::size_t>(caret_.col));
    const std::wstring suffix = currentLine.substr(static_cast<std::size_t>(caret_.col));

    if (parts.size() == 1) {
        currentLine = prefix + parts[0] + suffix;
        caret_.col = static_cast<int>(prefix.size() + parts[0].size());
    } else {
        currentLine = prefix + parts.front();
        int insertAt = caret_.line + 1;
        for (std::size_t k = 1; k + 1 < parts.size(); ++k) {
            lines_.insert(lines_.begin() + insertAt, parts[k]);
            ++insertAt;
        }
        lines_.insert(lines_.begin() + insertAt, parts.back() + suffix);
        caret_.line = insertAt;
        caret_.col = static_cast<int>(parts.back().size());
    }
    anchor_ = caret_;
}

void CodeEditor::InsertText(const std::wstring& text) {
    if (text.empty() && !HasSelection()) return;
    PushUndo();
    errorLine_ = -1;
    ReplaceSelectionRaw(text);
    dragging_ = false;
    EnsureCaretVisible();
    NotifyTextChanged();
}

void CodeEditor::Backspace() {
    if (!HasSelection()) {
        if (caret_.col == 0 && caret_.line == 0) return;
        PushUndo();
        errorLine_ = -1;
        if (caret_.col > 0) {
            std::wstring& line = lines_[static_cast<std::size_t>(caret_.line)];
            line.erase(static_cast<std::size_t>(caret_.col - 1), 1);
            --caret_.col;
        } else {
            const int prev = caret_.line - 1;
            const int prevLength = static_cast<int>(lines_[static_cast<std::size_t>(prev)].size());
            lines_[static_cast<std::size_t>(prev)] += lines_[static_cast<std::size_t>(caret_.line)];
            lines_.erase(lines_.begin() + caret_.line);
            caret_ = Pos{prev, prevLength};
        }
        anchor_ = caret_;
    } else {
        PushUndo();
        errorLine_ = -1;
        DeleteSelectionRaw();
    }
    dragging_ = false;
    EnsureCaretVisible();
    NotifyTextChanged();
}

void CodeEditor::DeleteForward() {
    if (HasSelection()) {
        PushUndo();
        errorLine_ = -1;
        DeleteSelectionRaw();
        dragging_ = false;
        EnsureCaretVisible();
        NotifyTextChanged();
        return;
    }
    std::wstring& line = lines_[static_cast<std::size_t>(caret_.line)];
    if (caret_.col < static_cast<int>(line.size())) {
        PushUndo();
        errorLine_ = -1;
        line.erase(static_cast<std::size_t>(caret_.col), 1);
    } else if (caret_.line + 1 < static_cast<int>(lines_.size())) {
        PushUndo();
        errorLine_ = -1;
        line += lines_[static_cast<std::size_t>(caret_.line + 1)];
        lines_.erase(lines_.begin() + caret_.line + 1);
    } else {
        return;
    }
    anchor_ = caret_;
    dragging_ = false;
    EnsureCaretVisible();
    NotifyTextChanged();
}

void CodeEditor::InsertNewline() {
    Pos reference = caret_;
    if (HasSelection()) {
        Pos start, end;
        GetSelection(start, end);
        reference = start;
    }
    const std::wstring& line = lines_[static_cast<std::size_t>(std::clamp(reference.line, 0,
                                                       static_cast<int>(lines_.size()) - 1))];
    std::size_t leading = 0;
    while (leading < line.size() && line[leading] == L' ') ++leading;
    std::wstring indent;
    if (leading < line.size()) {
        indent = line.substr(0, leading);
        std::size_t last = line.find_last_not_of(L" \t");
        if (last != std::wstring::npos && line[last] == L'{') indent += L"  ";
    }
    InsertText(L"\n" + indent);
}

void CodeEditor::InsertTab(bool outdent) {
    if (!outdent) {
        InsertText(L"  ");
        return;
    }
    // Remove up to two spaces immediately before the caret when only indentation precedes it.
    const std::wstring& line = lines_[static_cast<std::size_t>(caret_.line)];
    bool onlyIndent = true;
    for (int i = 0; i < caret_.col && i < static_cast<int>(line.size()); ++i) {
        if (line[static_cast<std::size_t>(i)] != L' ') onlyIndent = false;
    }
    if (!onlyIndent || caret_.col == 0) return;
    const int remove = std::min(2, caret_.col);
    PushUndo();
    errorLine_ = -1;
    lines_[static_cast<std::size_t>(caret_.line)].erase(static_cast<std::size_t>(caret_.col - remove),
                                                 static_cast<std::size_t>(remove));
    caret_.col -= remove;
    anchor_ = caret_;
    EnsureCaretVisible();
    NotifyTextChanged();
}

void CodeEditor::CopySelection() const {
    if (!HasSelection()) return;
    Pos start, end;
    GetSelection(start, end);
    std::wstring text;
    if (start.line == end.line) {
        text = lines_[static_cast<std::size_t>(start.line)].substr(static_cast<std::size_t>(start.col),
                                                              static_cast<std::size_t>(end.col - start.col));
    } else {
        text = lines_[static_cast<std::size_t>(start.line)].substr(static_cast<std::size_t>(start.col));
        for (int line = start.line + 1; line < end.line; ++line) {
            text.push_back(L'\n');
            text += lines_[static_cast<std::size_t>(line)];
        }
        text.push_back(L'\n');
        text += lines_[static_cast<std::size_t>(end.line)].substr(0, static_cast<std::size_t>(end.col));
    }
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    const std::size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        void* ptr = GlobalLock(memory);
        if (ptr) {
            std::memcpy(ptr, text.c_str(), bytes);
            GlobalUnlock(memory);
            if (!SetClipboardData(CF_UNICODETEXT, memory)) GlobalFree(memory);
        } else {
            GlobalFree(memory);
        }
    }
    CloseClipboard();
}

void CodeEditor::CutSelection() {
    if (!HasSelection()) return;
    CopySelection();
    PushUndo();
    errorLine_ = -1;
    DeleteSelectionRaw();
    dragging_ = false;
    EnsureCaretVisible();
    NotifyTextChanged();
}

void CodeEditor::PasteClipboard() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return;
    if (!OpenClipboard(nullptr)) return;
    std::wstring text;
    if (HGLOBAL memory = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* ptr = static_cast<const wchar_t*>(GlobalLock(memory))) {
            text = ptr;
            GlobalUnlock(memory);
        }
    }
    CloseClipboard();
    if (text.empty()) return;
    // Normalise Windows line endings so the editor's line model stays consistent.
    std::wstring normalized;
    normalized.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'\r') {
            if (i + 1 < text.size() && text[i + 1] == L'\n') ++i;
            normalized.push_back(L'\n');
        } else {
            normalized.push_back(text[i]);
        }
    }
    InsertText(normalized);
}

// ---------------------------------------------------------------------------
// Caret movement
// ---------------------------------------------------------------------------

void CodeEditor::MoveHorizontal(int direction, bool extend) {
    if (HasSelection() && !extend) {
        Pos start, end;
        GetSelection(start, end);
        caret_ = anchor_ = (direction < 0 ? start : end);
        EnsureCaretVisible();
        return;
    }
    if (direction < 0) {
        if (caret_.col > 0) {
            --caret_.col;
        } else if (caret_.line > 0) {
            --caret_.line;
            caret_.col = static_cast<int>(lines_[static_cast<std::size_t>(caret_.line)].size());
        }
    } else {
        const int len = static_cast<int>(lines_[static_cast<std::size_t>(caret_.line)].size());
        if (caret_.col < len) {
            ++caret_.col;
        } else if (caret_.line + 1 < static_cast<int>(lines_.size())) {
            ++caret_.line;
            caret_.col = 0;
        }
    }
    if (!extend) anchor_ = caret_;
    EnsureCaretVisible();
}

void CodeEditor::MoveVertical(int direction, bool extend) {
    if (HasSelection() && !extend) {
        Pos start, end;
        GetSelection(start, end);
        caret_ = anchor_ = (direction < 0 ? start : end);
        EnsureCaretVisible();
        return;
    }
    const int targetLine = std::clamp(caret_.line + direction, 0, static_cast<int>(lines_.size()) - 1);
    const int maxCol = static_cast<int>(lines_[static_cast<std::size_t>(targetLine)].size());
    caret_.line = targetLine;
    caret_.col = std::min(caret_.col, maxCol);
    if (!extend) anchor_ = caret_;
    EnsureCaretVisible();
}

void CodeEditor::MoveHome(bool extend, bool toFileStart) {
    const Pos before = caret_;
    if (toFileStart) {
        caret_ = Pos{0, 0};
    } else {
        caret_.col = 0;
    }
    if (!extend) {
        anchor_ = caret_;
    } else if (anchor_.line == before.line && anchor_.col == before.col) {
        // keep anchor where it is
    }
    EnsureCaretVisible();
}

void CodeEditor::MoveEnd(bool extend, bool toFileEnd) {
    if (toFileEnd) {
        caret_ = EndPos();
    } else {
        caret_.col = static_cast<int>(lines_[static_cast<std::size_t>(caret_.line)].size());
    }
    if (!extend) anchor_ = caret_;
    EnsureCaretVisible();
}

void CodeEditor::MovePage(int pages, bool extend) {
    if (HasSelection() && !extend) {
        Pos start, end;
        GetSelection(start, end);
        caret_ = anchor_ = (pages < 0 ? start : end);
        EnsureCaretVisible();
        return;
    }
    const int step = std::max(1, VisibleLineCount() - 1);
    const int targetLine = std::clamp(caret_.line + pages * step, 0, static_cast<int>(lines_.size()) - 1);
    const int maxCol = static_cast<int>(lines_[static_cast<std::size_t>(targetLine)].size());
    caret_.line = targetLine;
    caret_.col = std::min(caret_.col, maxCol);
    if (!extend) anchor_ = caret_;
    EnsureCaretVisible();
}

bool CodeEditor::KeyDown(WPARAM key, bool ctrl, bool shift) {
    if (!focused_) return false;

    if (ctrl) {
        switch (key) {
            case 'A':
                anchor_ = Pos{0, 0};
                caret_ = EndPos();
                EnsureCaretVisible();
                return true;
            case 'C':
                CopySelection();
                return true;
            case 'X':
                CutSelection();
                return true;
            case 'V':
                PasteClipboard();
                return true;
            case 'Z':
                Undo();
                return true;
            case 'Y':
                Redo();
                return true;
            case VK_HOME:
                MoveHome(shift, true);
                return true;
            case VK_END:
                MoveEnd(shift, true);
                return true;
            default:
                return false;
        }
    }

    switch (key) {
        case VK_LEFT:   MoveHorizontal(-1, shift); return true;
        case VK_RIGHT:  MoveHorizontal(1, shift); return true;
        case VK_UP:     MoveVertical(-1, shift); return true;
        case VK_DOWN:   MoveVertical(1, shift); return true;
        case VK_HOME:   MoveHome(shift, false); return true;
        case VK_END:    MoveEnd(shift, false); return true;
        case VK_PRIOR:  MovePage(-1, shift); return true;
        case VK_NEXT:   MovePage(1, shift); return true;
        case VK_BACK:   Backspace(); return true;
        case VK_DELETE: DeleteForward(); return true;
        case VK_RETURN: InsertNewline(); return true;
        case VK_TAB:    InsertTab(shift); return true;
        default:        return false;
    }
}

void CodeEditor::CharInput(wchar_t ch) {
    if (!focused_) return;
    if (ch < 32 || ch == 127) return;
    InsertText(std::wstring(1, ch));
}

// ---------------------------------------------------------------------------
// Syntax colouring
// ---------------------------------------------------------------------------

std::vector<CodeEditor::Token> CodeEditor::TokenizeLine(const std::wstring& line,
                                                        bool& inBlockComment) const {
    std::vector<Token> tokens;
    const std::size_t n = line.size();
    std::size_t i = 0;
    bool expectFunctionName = false;
    auto push = [&tokens](std::size_t start, std::size_t len, TokenKind kind) {
        if (len > 0) tokens.push_back(Token{start, len, kind});
    };

    while (i < n) {
        if (inBlockComment) {
            const std::size_t end = line.find(L"*/", i);
            if (end == std::wstring::npos) {
                push(i, n - i, TokenKind::Comment);
                i = n;
            } else {
                push(i, end + 2 - i, TokenKind::Comment);
                i = end + 2;
                inBlockComment = false;
            }
            continue;
        }

        const wchar_t ch = line[i];

        if (ch == L'/' && i + 1 < n && line[i + 1] == L'/') {
            push(i, n - i, TokenKind::Comment);
            break;
        }
        if (ch == L'/' && i + 1 < n && line[i + 1] == L'*') {
            const std::size_t end = line.find(L"*/", i + 2);
            if (end == std::wstring::npos) {
                push(i, n - i, TokenKind::Comment);
                inBlockComment = true;
                i = n;
            } else {
                push(i, end + 2 - i, TokenKind::Comment);
                i = end + 2;
            }
            continue;
        }
        if (ch == L'\'' || ch == L'"' || ch == L'`') {
            std::size_t j = i + 1;
            while (j < n) {
                if (line[j] == L'\\') {
                    j += 2;
                    continue;
                }
                if (line[j] == ch) {
                    ++j;
                    break;
                }
                ++j;
            }
            j = std::min(j, n);
            push(i, j - i, TokenKind::String);
            i = j;
            expectFunctionName = false;
            continue;
        }
        if (ch >= L'0' && ch <= L'9') {
            std::size_t j = i + 1;
            while (j < n && (IsIdentPart(line[j]) || line[j] == L'.')) ++j;
            push(i, j - i, TokenKind::Number);
            i = j;
            expectFunctionName = false;
            continue;
        }
        if (IsIdentStart(ch)) {
            std::size_t j = i + 1;
            while (j < n && IsIdentPart(line[j])) ++j;
            const std::wstring word = line.substr(i, j - i);
            TokenKind kind = TokenKind::Plain;
            if (word == L"function") {
                kind = TokenKind::Keyword;
                expectFunctionName = true;
            } else if (expectFunctionName) {
                kind = TokenKind::Function;
                expectFunctionName = false;
            } else if (IsKeyword(word)) {
                kind = TokenKind::Keyword;
            } else if (IsBuiltin(word)) {
                kind = TokenKind::Builtin;
            }
            push(i, j - i, kind);
            i = j;
            continue;
        }

        // Whitespace and operators: group until something interesting starts.
        std::size_t j = i + 1;
        while (j < n) {
            const wchar_t c = line[j];
            if (IsIdentStart(c) || (c >= L'0' && c <= L'9') || c == L'\'' || c == L'"' ||
                c == L'`' || c == L'/') {
                break;
            }
            ++j;
        }
        bool onlyWhitespace = true;
        for (std::size_t k = i; k < j; ++k) {
            if (line[k] != L' ' && line[k] != L'\t') {
                onlyWhitespace = false;
                break;
            }
        }
        if (!onlyWhitespace) expectFunctionName = false;
        push(i, j - i, TokenKind::Plain);
        i = j;
    }
    return tokens;
}

std::vector<unsigned char> CodeEditor::ComputeBlockCommentStates(int upToLine) const {
    std::vector<unsigned char> states(static_cast<std::size_t>(upToLine) + 1, 0);
    bool inBlock = false;
    for (int li = 0; li <= upToLine && li < static_cast<int>(lines_.size()); ++li) {
        states[static_cast<std::size_t>(li)] = inBlock ? 1 : 0;
        const std::wstring& line = lines_[static_cast<std::size_t>(li)];
        std::size_t i = 0;
        while (i < line.size()) {
            if (inBlock) {
                const std::size_t end = line.find(L"*/", i);
                if (end == std::wstring::npos) break;
                inBlock = false;
                i = end + 2;
                continue;
            }
            const wchar_t ch = line[i];
            if (ch == L'/' && i + 1 < line.size() && line[i + 1] == L'/') break;
            if (ch == L'/' && i + 1 < line.size() && line[i + 1] == L'*') {
                inBlock = true;
                i += 2;
                continue;
            }
            if (ch == L'\'' || ch == L'"' || ch == L'`') {
                std::size_t j = i + 1;
                while (j < line.size()) {
                    if (line[j] == L'\\') {
                        j += 2;
                        continue;
                    }
                    if (line[j] == ch) {
                        ++j;
                        break;
                    }
                    ++j;
                }
                i = std::min(j, line.size());
                continue;
            }
            ++i;
        }
    }
    return states;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void CodeEditor::Render(const UiRenderContext& ctx) const {
    const bool blink = (ctx.activeEditor == nullptr || ctx.activeEditor == this) ? ctx.caretVisible : true;
    RenderInternal(ctx.g, ctx.fonts, blink);
}

void CodeEditor::RenderInternal(Gdiplus::Graphics& g, const Fonts& fonts, bool caretVisible) const {
    const Gdiplus::RectF rect = bounds_;
    FillRoundedRect(g, rect, 10.0f, Rgb(pal::Panel));
    DrawRoundedRect(g, rect, 10.0f, focused_ ? Rgb(pal::Accent, 235) : Rgb(0x263654), focused_ ? 1.6f : 1.0f);

    if (lines_.empty()) return;

    Gdiplus::GraphicsState outerState = g.Save();
    Gdiplus::GraphicsPath clipPath;
    BuildRoundedRectPath(clipPath, Gdiplus::RectF(rect.X + 1.0f, rect.Y + 1.0f, rect.Width - 2.0f, rect.Height - 2.0f), 9.0f);
    g.SetClip(&clipPath);

    const float codeLeft = rect.X + kGutterWidth;
    Gdiplus::SolidBrush gutterBrush(Rgb(0x0A1221));
    g.FillRectangle(&gutterBrush, rect.X, rect.Y, kGutterWidth + 1.0f, rect.Height);
    DrawLine(g, codeLeft, rect.Y, codeLeft, rect.Y + rect.Height, Rgb(0x1B2942), 1.0f);

    const int visible = VisibleLineCount();
    const int maxFirst = std::max(0, static_cast<int>(lines_.size()) - visible);
    const int first = std::clamp(firstLine_, 0, maxFirst);
    const int last = std::min(static_cast<int>(lines_.size()) - 1, first + visible + 1);
    const float textX = codeLeft + kPadX - scrollX_;
    const float textTop = rect.Y + kPadY;

    const std::vector<unsigned char> blockStates = ComputeBlockCommentStates(last);

    Pos selStart{}, selEnd{};
    const bool hasSel = HasSelection();
    if (hasSel) GetSelection(selStart, selEnd);

    for (int li = first; li <= last; ++li) {
        const float y = textTop + static_cast<float>(li - first) * kLineHeight;
        if (y > rect.Y + rect.Height + kLineHeight) break;
        const std::wstring& line = lines_[static_cast<std::size_t>(li)];
        const bool isActive = focused_ && li == caret_.line;
        const bool isError = errorLine_ == li + 1;

        if (isError) {
            Gdiplus::SolidBrush bg(Rgb(pal::Red, 30));
            g.FillRectangle(&bg, codeLeft + 1.0f, y - 1.0f, rect.Width - kGutterWidth - 2.0f, kLineHeight);
        } else if (isActive) {
            Gdiplus::SolidBrush bg(Rgb(pal::Accent, 20));
            g.FillRectangle(&bg, codeLeft + 1.0f, y - 1.0f, rect.Width - kGutterWidth - 2.0f, kLineHeight);
        }

        if (isActive || isError) {
            const Gdiplus::Color barColor = isError ? Rgb(pal::Red) : Rgb(pal::Accent);
            FillRoundedRect(g, Gdiplus::RectF(rect.X + 4.0f, y + 3.0f, 2.5f, kLineHeight - 6.0f), 1.2f, barColor);
        }

        const std::wstring number = std::to_wstring(li + 1);
        const Gdiplus::Color numberColor = isError ? Rgb(pal::Red)
                                          : isActive ? Rgb(pal::AccentBright)
                                                     : Rgb(0x4B5D7E);
        DrawTextInRect(g, number, fonts.codeLineNo,
                 Gdiplus::RectF(rect.X + 4.0f, y, kGutterWidth - 11.0f, kLineHeight), numberColor,
                 Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

        Gdiplus::GraphicsState lineState = g.Save();
        g.SetClip(Gdiplus::RectF(codeLeft + 1.0f, rect.Y + 1.0f, std::max(0.0f, rect.Width - kGutterWidth - 2.0f),
                                 rect.Height - 2.0f),
                  Gdiplus::CombineModeIntersect);

        // Selection highlight.
        if (hasSel && li >= selStart.line && li <= selEnd.line) {
            int c0 = (li == selStart.line) ? selStart.col : 0;
            int c1 = (li == selEnd.line) ? selEnd.col : static_cast<int>(line.size());
            if (c1 < c0) c1 = c0;
            const float x0 = textX + PrefixWidth(li, c0);
            const float x1 = textX + PrefixWidth(li, c1);
            float width = x1 - x0;
            if (width < 1.0f) width = 4.0f;  // show selected newline / empty line
            Gdiplus::SolidBrush selBrush(Rgb(pal::Accent, 84));
            g.FillRectangle(&selBrush, x0, y + 1.0f, width, kLineHeight - 2.0f);
        }

        // Syntax-highlighted tokens. Adjacent tokens of the same kind (e.g.
        // indentation + identifier + punctuation runs) are merged into a single
        // DrawString call to keep the editor fast at 60 fps.
        bool inBlock = blockStates[static_cast<std::size_t>(li)] != 0;
        const std::vector<Token> tokens = TokenizeLine(line, inBlock);
        float x = textX;
        std::size_t ti = 0;
        while (ti < tokens.size()) {
            std::size_t tj = ti + 1;
            while (tj < tokens.size() && tokens[tj].kind == tokens[ti].kind &&
                   tokens[tj].start == tokens[tj - 1].start + tokens[tj - 1].len) {
                ++tj;
            }
            const std::size_t start = tokens[ti].start;
            const std::size_t end = tokens[tj - 1].start + tokens[tj - 1].len;
            float runWidth = 0.0f;
            for (std::size_t k = start; k < end && k < line.size(); ++k) runWidth += CharCellWidth(line[k]);
            if (start < line.size()) {
                const std::wstring piece = line.substr(start, std::min(end, line.size()) - start);
                const Gdiplus::Font& font =
                    (tokens[ti].kind == TokenKind::Comment) ? fonts.codeItalic : fonts.code;
                DrawTextExact(g, piece, font, x, y + 1.5f, TokenColor(tokens[ti].kind));
            }
            x += runWidth;
            ti = tj;
        }

        // Caret.
        if (isActive && caretVisible) {
            const float caretX = textX + PrefixWidth(li, caret_.col);
            DrawLine(g, caretX, y + 2.0f, caretX, y + kLineHeight - 2.0f, Rgb(0xF4F7FF), 1.6f);
        }

        g.Restore(lineState);
    }

    // Vertical scrollbar thumb.
    const int totalLines = static_cast<int>(lines_.size());
    if (totalLines > visible) {
        const float trackTop = rect.Y + 7.0f;
        const float trackHeight = rect.Height - 14.0f;
        const float thumbHeight = std::max(22.0f, trackHeight * static_cast<float>(visible) / static_cast<float>(totalLines));
        const float progress = static_cast<float>(first) / static_cast<float>(std::max(1, totalLines - visible));
        const float thumbY = trackTop + (trackHeight - thumbHeight) * progress;
        FillRoundedRect(g, Gdiplus::RectF(rect.X + rect.Width - 6.0f, thumbY, 3.0f, thumbHeight), 1.5f,
                        Rgb(pal::Accent, focused_ ? 140 : 90));
    }

    // Horizontal scrollbar thumb.
    const float viewWidth = std::max(10.0f, rect.Width - kGutterWidth - 2.0f * kPadX);
    const float contentWidth = MaxLineWidth();
    if (contentWidth > viewWidth + 1.0f) {
        const float trackLeft = codeLeft + 7.0f;
        const float trackWidth = rect.Width - kGutterWidth - 15.0f;
        const float thumbWidth = std::max(24.0f, trackWidth * viewWidth / contentWidth);
        const float progress = scrollX_ / std::max(1.0f, contentWidth - viewWidth);
        const float thumbX = trackLeft + (trackWidth - thumbWidth) * std::clamp(progress, 0.0f, 1.0f);
        FillRoundedRect(g, Gdiplus::RectF(thumbX, rect.Y + rect.Height - 6.0f, thumbWidth, 3.0f), 1.5f,
                        Rgb(pal::Accent, focused_ ? 130 : 80));
    }

    g.Restore(outerState);
}

}  // namespace vs::ui
