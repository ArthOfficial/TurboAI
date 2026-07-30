#pragma once

#include "config/AppConfig.h"

#include <string>

namespace turboai {

class ConfigStore {
public:
    explicit ConfigStore(const std::wstring& iniPath);

    AppConfig Load() const;
    bool Save(const AppConfig& config) const;

private:
    std::wstring ReadString(const wchar_t* key, const std::wstring& fallback) const;
    bool WriteString(const wchar_t* key, const std::wstring& value) const;

    std::wstring iniPath_;
};

}  // namespace turboai
