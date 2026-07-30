#pragma once

#include <string>

namespace turboai {

std::string ToUtf8(const std::wstring& value);
std::wstring FromUtf8(const std::string& value);
std::wstring Trim(const std::wstring& value);

}  // namespace turboai
