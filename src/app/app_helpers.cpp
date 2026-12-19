#include "app/app_helpers.h"

#include "common/text_util.h"

namespace vs::detail {

int ParseErrorLineFromMessage(const std::string& utf8) {
    const std::wstring text = Utf8ToWide(utf8);
    const wchar_t* needles[] = {L"<custom>:", L"<generator>:"};
    for (const wchar_t* needle : needles) {
        const std::wstring marker = needle;
        const std::size_t pos = text.find(marker);
        if (pos == std::wstring::npos) continue;
        std::size_t i = pos + marker.size();
        int line = 0;
        bool any = false;
        while (i < text.size() && text[i] >= L'0' && text[i] <= L'9') {
            line = line * 10 + static_cast<int>(text[i] - L'0');
            any = true;
            ++i;
        }
        if (any) return line;
    }
    return -1;
}

}  // namespace vs::detail
