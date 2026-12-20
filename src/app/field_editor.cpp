#include "app/field_editor.h"

#include <utility>

namespace vs {

void FieldEditor::SetText(int field, std::wstring text) {
    if (!ValidField(field)) return;
    texts_[field] = std::move(text);
}

const std::wstring& FieldEditor::Text(int field) const {
    static const std::wstring kEmpty;
    if (!ValidField(field)) return kEmpty;
    return texts_[field];
}

void FieldEditor::Begin(int field) {
    if (!ValidField(field)) return;
    editingField_ = field;
    buffer_ = texts_[field];
    selectAll_ = true;
}

void FieldEditor::Cancel() {
    if (editingField_ < 0) return;
    editingField_ = -1;
    buffer_.clear();
    selectAll_ = false;
}

void FieldEditor::Backspace() {
    if (editingField_ < 0) return;
    if (selectAll_) {
        buffer_.clear();
        selectAll_ = false;
    } else if (!buffer_.empty()) {
        buffer_.pop_back();
    }
}

void FieldEditor::AppendDigit(wchar_t ch) {
    if (editingField_ < 0 || ch < L'0' || ch > L'9') return;
    if (selectAll_) {
        buffer_.clear();
        selectAll_ = false;
    }
    std::size_t maxDigits = 3u;
    if (editingField_ == ui::FieldSize) {
        maxDigits = 4u;
    } else if (editingField_ == ui::FieldMaxSteps) {
        maxDigits = 8u;
    } else if (editingField_ == ui::FieldTimeout) {
        maxDigits = 7u;
    }
    if (buffer_.size() < maxDigits) buffer_.push_back(ch);
}

FieldEditor::CommitResult FieldEditor::Commit() {
    CommitResult result;
    if (editingField_ < 0) return result;
    result.field = editingField_;
    editingField_ = -1;
    for (wchar_t ch : buffer_) {
        if (ch >= L'0' && ch <= L'9') result.value = result.value * 10 + static_cast<int>(ch - L'0');
    }
    result.hasInput = !buffer_.empty();
    buffer_.clear();
    selectAll_ = false;
    return result;
}

}  // namespace vs
