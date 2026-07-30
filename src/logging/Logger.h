#pragma once

#include <mutex>
#include <string>

namespace turboai {

class Logger {
public:
    explicit Logger(const std::wstring& path);
    void Write(const std::wstring& message);

private:
    std::wstring path_;
    std::mutex mutex_;
};

}  // namespace turboai
