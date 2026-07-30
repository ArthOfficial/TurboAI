#include "common/Text.h"

#include <windows.h>

namespace turboai {

std::string ToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return std::string();
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                                         nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                        &result[0], size, nullptr, nullptr);
    return result;
}

std::wstring FromUtf8(const std::string& value) {
    if (value.empty()) {
        return std::wstring();
    }
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                         static_cast<int>(value.size()), nullptr, 0);
    if (size == 0) {
        return std::wstring();
    }
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()),
                        &result[0], size);
    return result;
}

std::wstring Trim(const std::wstring& value) {
    const std::wstring whitespace = L" \t\r\n";
    const std::wstring::size_type first = value.find_first_not_of(whitespace);
    if (first == std::wstring::npos) {
        return std::wstring();
    }
    const std::wstring::size_type last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

}  // namespace turboai
