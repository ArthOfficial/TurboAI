#include "source/SourceDocument.h"

#include <windows.h>

#include <algorithm>
#include <cctype>

namespace turboai {
namespace {

bool IsMainToken(const std::string& text, std::size_t index) {
    const bool leftBoundary = index == 0 || !(std::isalnum(static_cast<unsigned char>(text[index - 1])) || text[index - 1] == '_');
    const std::size_t after = index + 4;
    const bool rightBoundary = after >= text.size() || !(std::isalnum(static_cast<unsigned char>(text[after])) || text[after] == '_');
    return leftBoundary && rightBoundary;
}

std::wstring ErrorText(DWORD error) {
    wchar_t buffer[256] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0,
                   buffer, static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0])), nullptr);
    return buffer;
}

std::wstring BackupPath(const std::wstring& sourcePath) {
    SYSTEMTIME time = {};
    GetLocalTime(&time);
    wchar_t suffix[64] = {};
    wsprintfW(suffix, L".turboai-%04u%02u%02u-%02u%02u%02u-%03u.bak", time.wYear, time.wMonth,
              time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
    return sourcePath + suffix;
}

bool WriteAllBytes(const std::wstring& path, const std::string& content, std::wstring& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = ErrorText(GetLastError());
        return false;
    }

    DWORD written = 0;
    const BOOL writeOk = content.empty() || WriteFile(file, content.data(),
        static_cast<DWORD>(content.size()), &written, nullptr);
    const BOOL flushOk = writeOk && FlushFileBuffers(file);
    CloseHandle(file);
    if (!writeOk || !flushOk || written != content.size()) {
        error = ErrorText(GetLastError());
        DeleteFileW(path.c_str());
        return false;
    }
    return true;
}

std::string StripTrailingTurboComment(const std::string& source) {
    const std::string start = "/* ===== Turbo =====";
    const std::string end = "===== Turbo ===== */";
    std::size_t contentEnd = source.find_last_not_of(" \t\r\n");
    if (contentEnd == std::string::npos) {
        return source;
    }
    ++contentEnd;
    if (contentEnd < end.size() || source.compare(contentEnd - end.size(), end.size(), end) != 0) {
        return source;
    }
    const std::size_t blockStart = source.rfind(start, contentEnd - end.size());
    if (blockStart == std::string::npos) {
        return source;
    }
    return source.substr(0, blockStart);
}

std::string EscapeCommentTerminator(const std::string& reply) {
    std::string result(reply);
    std::string::size_type position = 0;
    while ((position = result.find("*/", position)) != std::string::npos) {
        result.replace(position, 2, "* /");
        position += 3;
    }
    return result;
}

}  // namespace

SourceValidationResult SourceDocument::Validate(const std::string& source) {
    if (source.empty()) {
        return SourceValidationResult{false, "Source is empty."};
    }

    int braces = 0;
    bool inString = false;
    bool inCharacter = false;
    bool inLineComment = false;
    bool inBlockComment = false;
    bool escaped = false;

    for (std::size_t index = 0; index < source.size(); ++index) {
        const char character = source[index];
        const char next = index + 1 < source.size() ? source[index + 1] : '\0';

        if (inLineComment) {
            inLineComment = character != '\n';
            continue;
        }
        if (inBlockComment) {
            if (character == '*' && next == '/') {
                inBlockComment = false;
                ++index;
            }
            continue;
        }
        if (inString || inCharacter) {
            if (!escaped && ((inString && character == '"') || (inCharacter && character == '\''))) {
                inString = false;
                inCharacter = false;
            }
            escaped = !escaped && character == '\\';
            if (character != '\\') {
                escaped = false;
            }
            continue;
        }
        if (character == '/' && next == '/') {
            inLineComment = true;
            ++index;
            continue;
        }
        if (character == '/' && next == '*') {
            inBlockComment = true;
            ++index;
            continue;
        }
        if (character == '"') {
            inString = true;
            escaped = false;
            continue;
        }
        if (character == '\'') {
            inCharacter = true;
            escaped = false;
            continue;
        }
        if (character == '{') {
            ++braces;
        } else if (character == '}') {
            --braces;
            if (braces < 0) {
                return SourceValidationResult{false, "Unbalanced braces."};
            }
        }
    }

    if (braces != 0) {
        return SourceValidationResult{false, "Unbalanced braces."};
    }
    if (inString || inCharacter || inBlockComment) {
        return SourceValidationResult{false, "Unterminated literal or comment."};
    }

    for (std::size_t index = 0; index + 4 <= source.size(); ++index) {
        if (source.compare(index, 4, "main") == 0 && IsMainToken(source, index)) {
            std::size_t cursor = index + 4;
            while (cursor < source.size() && std::isspace(static_cast<unsigned char>(source[cursor]))) {
                ++cursor;
            }
            if (cursor < source.size() && source[cursor] == '(') {
                return SourceValidationResult{true, ""};
            }
        }
    }
    return SourceValidationResult{false, "No main function found."};
}

std::string SourceDocument::PrepareEditedSource(const std::string& source, const std::string& status) {
    const std::string prefix = "// Turbo: " + status + "\n";
    const bool hasBom = source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
                        static_cast<unsigned char>(source[1]) == 0xBB && static_cast<unsigned char>(source[2]) == 0xBF;
    const std::size_t start = hasBom ? 3 : 0;
    const std::size_t firstNewline = source.find('\n', start);
    const std::string firstLine = source.substr(start, firstNewline == std::string::npos ? std::string::npos : firstNewline - start);
    const std::string bom = hasBom ? source.substr(0, 3) : std::string();
    if (firstLine.compare(0, 9, "// Turbo:") == 0) {
        const std::size_t rest = firstNewline == std::string::npos ? source.size() : firstNewline + 1;
        return bom + prefix + source.substr(rest);
    }
    return bom + prefix + source.substr(start);
}

std::string SourceDocument::PrepareTurboComment(const std::string& source, const std::string& reply) {
    std::string original = StripTrailingTurboComment(source);
    if (!original.empty() && original[original.size() - 1] != '\n' && original[original.size() - 1] != '\r') {
        original += '\n';
    }
    return original + "/* ===== Turbo =====\n" + EscapeCommentTerminator(reply) +
        "\n===== Turbo ===== */\n";
}

AppliedRevision SourceDocument::ApplyRevision(const std::wstring& sourcePath, const std::string& source,
                                              const std::string& status) {
    const SourceValidationResult validation = Validate(source);
    if (!validation.valid) {
        return AppliedRevision{false, L"", std::wstring(validation.message.begin(), validation.message.end())};
    }

    const std::wstring backupPath = BackupPath(sourcePath);
    if (!CopyFileW(sourcePath.c_str(), backupPath.c_str(), TRUE)) {
        return AppliedRevision{false, L"", ErrorText(GetLastError())};
    }

    const std::wstring temporaryPath = sourcePath + L".turboai-writing.tmp";
    DeleteFileW(temporaryPath.c_str());
    std::wstring error;
    if (!WriteAllBytes(temporaryPath, PrepareEditedSource(source, status), error)) {
        return AppliedRevision{false, backupPath, error};
    }

    if (!ReplaceFileW(sourcePath.c_str(), temporaryPath.c_str(), nullptr, REPLACEFILE_WRITE_THROUGH,
                      nullptr, nullptr)) {
        error = ErrorText(GetLastError());
        DeleteFileW(temporaryPath.c_str());
        return AppliedRevision{false, backupPath, error};
    }
    return AppliedRevision{true, backupPath, L""};
}

AppliedRevision SourceDocument::ApplyTurboComment(const std::wstring& sourcePath, const std::string& source,
                                                  const std::string& reply) {
    const std::string original = StripTrailingTurboComment(source);
    const SourceValidationResult validation = Validate(original);
    if (!validation.valid) {
        return AppliedRevision{false, L"", std::wstring(validation.message.begin(), validation.message.end())};
    }

    const std::wstring backupPath = BackupPath(sourcePath);
    if (!CopyFileW(sourcePath.c_str(), backupPath.c_str(), TRUE)) {
        return AppliedRevision{false, L"", ErrorText(GetLastError())};
    }

    const std::wstring temporaryPath = sourcePath + L".turboai-writing.tmp";
    DeleteFileW(temporaryPath.c_str());
    std::wstring error;
    if (!WriteAllBytes(temporaryPath, PrepareTurboComment(source, reply), error)) {
        return AppliedRevision{false, backupPath, error};
    }

    if (!ReplaceFileW(sourcePath.c_str(), temporaryPath.c_str(), nullptr, REPLACEFILE_WRITE_THROUGH,
                      nullptr, nullptr)) {
        error = ErrorText(GetLastError());
        DeleteFileW(temporaryPath.c_str());
        return AppliedRevision{false, backupPath, error};
    }
    return AppliedRevision{true, backupPath, L""};
}

}  // namespace turboai
