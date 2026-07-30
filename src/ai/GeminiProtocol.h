#pragma once

#include <windows.h>

#include <string>

namespace turboai {

enum class ReplyDestination {
    Response,
    Comment
};

struct GeminiReply {
    bool valid = false;
    ReplyDestination destination = ReplyDestination::Response;
    std::string text;
    std::wstring error;
};

GeminiReply InterpretTurboText(const std::string& text);
GeminiReply ParseGeminiReply(const std::string& responseBody);
std::wstring DescribeGeminiHttpFailure(DWORD statusCode, const std::string& responseBody);

}  // namespace turboai
