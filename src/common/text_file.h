#pragma once

#include <cstddef>
#include <string>

namespace vs {

// If `path` is relative and `baseDir` is non-empty, resolves it against baseDir;
// the result is normalised to a full path when possible.
std::wstring ResolvePathFrom(const std::wstring& baseDir, const std::wstring& path);

// UTF-8 text file helpers (binary read/write, no newline translation).
bool ReadTextFileUtf8(const std::wstring& path, std::size_t maxBytes, std::string& outUtf8,
                      std::wstring& outError);
bool WriteTextFileUtf8(const std::wstring& path, const std::string& utf8, std::wstring& outError);

std::wstring DirectoryOf(const std::wstring& path);
std::wstring FileNameOf(const std::wstring& path);
bool HasExtension(const std::wstring& path, const wchar_t* extension);

}  // namespace vs
