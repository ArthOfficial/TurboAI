cmake_minimum_required(VERSION 3.21)

project(TurboAI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus)
endif()

add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601)

enable_testing()

add_executable(turboai_tests
    src/common/Text.cpp
    src/config/ConfigStore.cpp
    src/ai/GeminiProtocol.cpp
    src/hotkey/Hotkey.cpp
    src/logging/Logger.cpp
    src/ui/OverlayLayout.cpp
    src/ui/OverlayPlacement.cpp
    src/source/SourceDocument.cpp
    tests/TestHarness.cpp
    tests/test_main.cpp
    tests/config_tests.cpp
    tests/gemini_protocol_tests.cpp
    tests/source_document_tests.cpp
    tests/hotkey_tests.cpp
    tests/logger_tests.cpp
    tests/overlay_layout_tests.cpp
    tests/overlay_placement_tests.cpp
)

target_include_directories(turboai_tests PRIVATE src tests)

add_test(NAME turboai_tests COMMAND turboai_tests)

add_executable(TurboAI WIN32
    src/main.cpp
    src/ai/GeminiProtocol.cpp
    src/common/Text.cpp
    src/config/ConfigStore.cpp
    src/hotkey/Hotkey.cpp
    src/logging/Logger.cpp
    src/ui/OverlayLayout.cpp
    src/ui/OverlayPlacement.cpp
    src/source/SourceDocument.cpp
)

target_include_directories(TurboAI PRIVATE src)
target_link_libraries(TurboAI PRIVATE comctl32 comdlg32 user32 winhttp)
