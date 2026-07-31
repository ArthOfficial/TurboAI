#include "ai/GeminiProtocol.h"

#include <cctype>

namespace turboai {
namespace {

void SkipWhitespace(const std::string& text, std::size_t& cursor) {
    while (cursor < text.size() && std::isspace(static_cast<unsigned char>(text[cursor]))) {
        ++cursor;
    }
}

bool ReadHexValue(const std::string& text, std::size_t& cursor, unsigned int& value) {
    if (cursor + 4 > text.size()) {
        return false;
    }
    value = 0;
    for (int index = 0; index < 4; ++index) {
        const char character = text[cursor++];
        value <<= 4;
        if (character >= '0' && character <= '9') {
            value += static_cast<unsigned int>(character - '0');
        } else if (character >= 'a' && character <= 'f') {
            value += static_cast<unsigned int>(character - 'a' + 10);
        } else if (character >= 'A' && character <= 'F') {
            value += static_cast<unsigned int>(character - 'A' + 10);
        } else {
            return false;
        }
    }
    return true;
}

void AppendUtf8(std::string& value, unsigned int codePoint) {
    if (codePoint <= 0x7F) {
        value += static_cast<char>(codePoint);
    } else if (codePoint <= 0x7FF) {
        value += static_cast<char>(0xC0 | (codePoint >> 6));
        value += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else if (codePoint <= 0xFFFF) {
        value += static_cast<char>(0xE0 | (codePoint >> 12));
        value += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        value += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        value += static_cast<char>(0xF0 | (codePoint >> 18));
        value += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        value += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        value += static_cast<char>(0x80 | (codePoint & 0x3F));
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
            case 'u': {
                unsigned int codePoint = 0;
                if (!ReadHexValue(text, cursor, codePoint)) {
                    return false;
                }
                if (codePoint >= 0xD800 && codePoint <= 0xDBFF && cursor + 6 <= text.size() &&
                    text[cursor] == '\\' && text[cursor + 1] == 'u') {
                    std::size_t lowCursor = cursor + 2;
                    unsigned int lowSurrogate = 0;
                    if (ReadHexValue(text, lowCursor, lowSurrogate) && lowSurrogate >= 0xDC00 && lowSurrogate <= 0xDFFF) {
                        cursor = lowCursor;
                        codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (lowSurrogate - 0xDC00);
                    }
                }
                if (codePoint >= 0xD800 && codePoint <= 0xDFFF) {
                    value += '?';
                } else {
                    AppendUtf8(value, codePoint);
                }
                break;
            }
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

std::string NormalizeLineEndings(const std::string& text) {
    std::string result;
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] == '\r') {
            if (index + 1 < text.size() && text[index + 1] == '\n') {
                ++index;
            }
            result += '\n';
        } else {
            result += text[index];
        }
    }
    return result;
}

bool ExtractTurboProgram(const std::string& reply, std::string& program, std::wstring& error) {
    std::string code = NormalizeLineEndings(reply);
    const std::size_t openingFence = code.find("```");
    if (openingFence != std::string::npos) {
        const std::size_t openingLineEnd = code.find('\n', openingFence);
        if (openingLineEnd == std::string::npos) {
            error = L"Turbo returned an incomplete code block.";
            return false;
        }
        const std::size_t closingFence = code.find("```", openingLineEnd + 1);
        if (closingFence == std::string::npos) {
            error = L"Turbo returned an incomplete code block.";
            return false;
        }
        code = code.substr(openingLineEnd + 1, closingFence - openingLineEnd - 1);
    }
    while (!code.empty() && code[0] == '\n') {
        code.erase(0, 1);
    }
    while (!code.empty() && code[code.size() - 1] == '\n') {
        code.erase(code.size() - 1);
    }

    const std::string requiredStart =
        "#include<iostream.h>\n#include<conio.h>\nvoid main()\n{";
    if (code.compare(0, requiredStart.size(), requiredStart) != 0) {
        error = L"Turbo did not return a simple Turbo C++ program starting with iostream.h, conio.h, void main(), and clrscr().";
        return false;
    }
    std::size_t clrscrPosition = requiredStart.size();
    while (clrscrPosition < code.size() &&
           (code[clrscrPosition] == ' ' || code[clrscrPosition] == '\t' || code[clrscrPosition] == '\n')) {
        ++clrscrPosition;
    }
    if (code.compare(clrscrPosition, 9, "clrscr();") != 0) {
        error = L"Turbo did not return a simple Turbo C++ program starting with iostream.h, conio.h, void main(), and clrscr().";
        return false;
    }
    program = code;
    return true;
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
        std::string program;
        if (!ExtractTurboProgram(remainder, program, result.error)) {
            result.valid = false;
            return result;
        }
        result.text = program;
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
