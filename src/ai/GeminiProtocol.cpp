#include "ai/GeminiProtocol.h"

#include <cctype>

namespace turboai {
namespace {

void SkipWhitespace(const std::string& text, std::size_t& cursor) {
    while (cursor < text.size() && std::isspace(static_cast<unsigned char>(text[cursor]))) {
        ++cursor;
    }
}

bool ReadJsonString(const std::string& text, std::size_t& cursor, std::string& value) {
    SkipWhitespace(text, cursor);
    if (cursor >= text.size() || text[cursor] != '"') {
        return false;
    }
    ++cursor;
    value.clear();
    bool escaped = false;
    while (cursor < text.size()) {
        const char character = text[cursor++];
        if (!escaped && character == '"') {
            return true;
        }
        if (escaped) {
            switch (character) {
            case 'b': value += '\b'; break;
            case 'f': value += '\f'; break;
            case 'n': value += '\n'; break;
            case 'r': value += '\r'; break;
            case 't': value += '\t'; break;
            case '"': case '\\': case '/': value += character; break;
            default: value += character; break;
            }
            escaped = false;
        } else if (character == '\\') {
            escaped = true;
        } else {
            value += character;
        }
    }
    return false;
}

bool ExtractString(const std::string& json, const std::string& key, std::string& value) {
    const std::string marker = "\"" + key + "\"";
    std::size_t cursor = json.find(marker);
    if (cursor == std::string::npos) {
        return false;
    }
    cursor = json.find(':', cursor + marker.size());
    if (cursor == std::string::npos) {
        return false;
    }
    ++cursor;
    return ReadJsonString(json, cursor, value);
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) {
        return L"";
    }
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) {
        return L"";
    }
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &result[0], size);
    return result;
}

}  // namespace

GeminiReply InterpretTurboText(const std::string& text) {
    GeminiReply result;
    if (text.empty()) {
        result.error = L"Gemini returned an empty response.";
        return result;
    }

    const std::size_t lineEnd = text.find('\n');
    std::string firstLine = text.substr(0, lineEnd);
    if (!firstLine.empty() && firstLine[firstLine.size() - 1] == '\r') {
        firstLine.erase(firstLine.size() - 1);
    }
    const std::string remainder = lineEnd == std::string::npos ? std::string() : text.substr(lineEnd + 1);

    result.valid = true;
    if (firstLine == "TURBO_DESTINATION: COMMENT") {
        result.destination = ReplyDestination::Comment;
        result.text = remainder;
    } else if (firstLine == "TURBO_DESTINATION: RESPONSE") {
        result.destination = ReplyDestination::Response;
        result.text = remainder;
    } else {
        result.destination = ReplyDestination::Response;
        result.text = text;
    }
    if (result.text.empty()) {
        result.valid = false;
        result.error = L"Gemini returned an empty response.";
    }
    return result;
}

GeminiReply ParseGeminiReply(const std::string& responseBody) {
    std::string text;
    if (!ExtractString(responseBody, "text", text)) {
        GeminiReply result;
        result.error = L"Gemini returned an unexpected response.";
        return result;
    }
    return InterpretTurboText(text);
}

std::wstring DescribeGeminiHttpFailure(DWORD statusCode, const std::string& responseBody) {
    std::wstring message;
    if (statusCode == 400) {
        message = L"Gemini rejected the request.";
    } else if (statusCode == 401 || statusCode == 403) {
        message = L"Gemini rejected the API key. Check the key in Settings.";
    } else if (statusCode == 404) {
        message = L"The configured Gemini model is unavailable.";
    } else if (statusCode == 429) {
        message = L"Gemini quota or rate limit exceeded. Try again later.";
    } else if (statusCode >= 500 && statusCode <= 599) {
        message = L"Gemini service error. Try again later.";
    } else {
        message = L"Gemini request failed with HTTP status " + std::to_wstring(statusCode) + L".";
    }

    std::string detail;
    if (ExtractString(responseBody, "message", detail) && !detail.empty()) {
        message += L" Details: " + Utf8ToWide(detail);
    }
    return message;
}

}  // namespace turboai
