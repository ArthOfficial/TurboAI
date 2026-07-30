#include "TestHarness.h"

#include "logging/Logger.h"

#include <windows.h>

#include <fstream>

namespace {

std::wstring TestLogPath() {
    wchar_t directory[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, directory);
    return std::wstring(directory) + L"TurboAI-logger-test.log";
}

std::string ReadText(const std::wstring& path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST(Logger, AppendsTimestampedMessages) {
    const std::wstring path = TestLogPath();
    DeleteFileW(path.c_str());
    turboai::Logger logger(path);
    logger.Write(L"Application started.");
    logger.Write(L"Overlay shown.");
    const std::string text = ReadText(path);
    ASSERT_TRUE(text.find("Application started.") != std::string::npos);
    ASSERT_TRUE(text.find("Overlay shown.") != std::string::npos);
    ASSERT_TRUE(text.find("[") != std::string::npos);
    DeleteFileW(path.c_str());
}
