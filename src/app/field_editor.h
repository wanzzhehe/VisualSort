#pragma once

#include <string>

#include "ui/core/ui_types.h"

namespace vs {

// Composed controller for the numeric input fields (value min/max, sort range
// L/R, data size, playback speed, script max steps and timeout). Owns display
// texts and the active edit buffer; range validation is performed by App when
// a commit is applied.
class FieldEditor {
public:
    struct CommitResult {
        int field = -1;
        bool hasInput = false;
        int value = 0;
    };

    FieldEditor() = default;

    void SetText(int field, std::wstring text);
    const std::wstring& Text(int field) const;

    bool IsEditing() const { return editingField_ >= 0; }
    int EditingField() const { return editingField_; }
    const std::wstring& Buffer() const { return buffer_; }
    bool SelectAll() const { return selectAll_; }

    void Begin(int field);
    void Cancel();
    void Backspace();
    void AppendDigit(wchar_t ch);
    CommitResult Commit();

private:
    static bool ValidField(int field) { return field >= 0 && field < ui::FieldCount; }

    std::wstring texts_[ui::FieldCount];
    int editingField_ = -1;
    std::wstring buffer_;
    bool selectAll_ = false;
};

}  // namespace vs
