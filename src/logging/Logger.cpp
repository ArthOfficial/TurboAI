#include "logging/Logger.h"

#include "common/Text.h"

#include <windows.h>

namespace turboai {

Logger::Logger(const std::wstring& path) : path_(path) {
}

void Logger::Write(const std::wstring& message) {
    std::lock_guard<std::mutex> guard(mutex_);
    SYSTEMTIME now = {};
    GetLocalTime(&now);
    wchar_t line[4096] = {};
    _snwprintf_s(line, _countof(line), _TRUNCATE, L"[%04u-%02u-%02u %02u:%02u:%02u] %s\r\n",
                 now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, message.c_str());
    const std::string utf8 = ToUtf8(line);
    HANDLE file = CreateFileW(path_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(file);
}

}  // namespace turboai
