#include "common/text_file.h"

#include <algorithm>
#include <cwctype>
#include <vector>

#include <windows.h>

namespace vs {

namespace {

bool IsAbsolutePath(const std::wstring& path) {
    if (path.empty()) return false;
    if (path[0] == L'\\' || path[0] == L'/') return true;
    return path.size() >= 2 && path[1] == L':';
}

std::wstring FormatLastError(const wchar_t* prefix) {
    return std::wstring(prefix) + L"（Windows 错误码 " + std::to_wstring(GetLastError()) + L"）";
}

}  // namespace

std::wstring ResolvePathFrom(const std::wstring& baseDir, const std::wstring& path) {
    std::wstring combined = path;
    if (!baseDir.empty() && !path.empty() && !IsAbsolutePath(path)) {
        combined = baseDir;
        if (combined.back() != L'\\' && combined.back() != L'/') combined.push_back(L'\\');
        combined += path;
    }
    if (combined.empty()) return combined;

    const DWORD needed = GetFullPathNameW(combined.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return combined;
    std::wstring full(static_cast<std::size_t>(needed), L'\0');
    const DWORD written = GetFullPathNameW(combined.c_str(), needed, full.data(), nullptr);
    if (written == 0 || written >= needed) return combined;
    full.resize(written);
    return full;
}

bool ReadTextFileUtf8(const std::wstring& path, std::size_t maxBytes, std::string& outUtf8,
                      std::wstring& outError) {
    outUtf8.clear();
    outError.clear();
    if (path.empty()) {
        outError = L"文件路径为空";
        return false;
    }

    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD errorCode = GetLastError();
        outError = std::wstring(L"无法打开文件“") + path + L"”（Windows 错误码 " +
                   std::to_wstring(errorCode) + L"）";
        return false;
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size)) {
        outError = FormatLastError(L"无法获取文件大小");
        CloseHandle(file);
        return false;
    }
    if (size.QuadPart < 0 || static_cast<unsigned long long>(size.QuadPart) > maxBytes) {
        outError = L"文件过大（上限 " + std::to_wstring(maxBytes) + L" 字节）";
        CloseHandle(file);
        return false;
    }

    const std::size_t total = static_cast<std::size_t>(size.QuadPart);
    outUtf8.resize(total);
    std::size_t offset = 0;
    while (offset < total) {
        DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(total - offset, 1u << 20));
        DWORD read = 0;
        if (!ReadFile(file, outUtf8.data() + offset, chunk, &read, nullptr)) {
            outError = FormatLastError(L"读取文件失败");
            CloseHandle(file);
            outUtf8.clear();
            return false;
        }
        if (read == 0) break;
        offset += read;
    }
    outUtf8.resize(offset);
    CloseHandle(file);
    // Strip a UTF-8 byte-order mark so callers never see it as content.
    if (outUtf8.size() >= 3 && static_cast<unsigned char>(outUtf8[0]) == 0xEF &&
        static_cast<unsigned char>(outUtf8[1]) == 0xBB && static_cast<unsigned char>(outUtf8[2]) == 0xBF) {
        outUtf8.erase(0, 3);
    }
    return true;
}

bool WriteTextFileUtf8(const std::wstring& path, const std::string& utf8, std::wstring& outError) {
    outError.clear();
    if (path.empty()) {
        outError = L"文件路径为空";
        return false;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD errorCode = GetLastError();
        outError = std::wstring(L"无法写入文件“") + path + L"”（Windows 错误码 " +
                   std::to_wstring(errorCode) + L"）";
        return false;
    }
    std::size_t offset = 0;
    while (offset < utf8.size()) {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(utf8.size() - offset, 1u << 20));
        if (!WriteFile(file, utf8.data() + offset, chunk, &written, nullptr)) {
            outError = FormatLastError(L"写入文件失败");
            CloseHandle(file);
            return false;
        }
        offset += written;
    }
    CloseHandle(file);
    return true;
}

std::wstring DirectoryOf(const std::wstring& path) {
    const std::size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return {};
    return path.substr(0, pos);
}

std::wstring FileNameOf(const std::wstring& path) {
    const std::size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? path : path.substr(pos + 1);
}

bool HasExtension(const std::wstring& path, const wchar_t* extension) {
    const std::size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring ext = path.substr(dot);
    std::wstring wanted = extension;
    auto lower = [](std::wstring s) {
        for (wchar_t& ch : s) ch = static_cast<wchar_t>(std::towlower(ch));
        return s;
    };
    return lower(ext) == lower(wanted);
}

}  // namespace vs
