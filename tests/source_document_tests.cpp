#include "TestHarness.h"

#include "source/SourceDocument.h"

#include <windows.h>

#include <fstream>

namespace {

std::string ReadFile(const std::wstring& path) {
    std::ifstream input(path.c_str(), std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

void WriteFile(const std::wstring& path, const std::string& content) {
    std::ofstream output(path.c_str(), std::ios::binary | std::ios::trunc);
    output.write(content.data(), static_cast<std::streamsize>(content.size()));
}

std::wstring TestSourcePath() {
    wchar_t directory[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, directory);
    return std::wstring(directory) + L"TurboAI-source-test.CPP";
}

bool Contains(const std::string& text, const std::string& search) {
    return text.find(search) != std::string::npos;
}

}  // namespace

TEST(SourceDocument, ReplacesStatusWithoutChangingProgramOutput) {
    const std::string source = "// Turbo: Fixed old problem\n#include<iostream.h>\nvoid main() { cout << \"OK\"; }\n";
    const std::string actual = turboai::SourceDocument::PrepareEditedSource(source, "Fixed missing semicolon");
    ASSERT_TRUE(actual.find("// Turbo: Fixed missing semicolon\n") == 0);
    ASSERT_TRUE(Contains(actual, "cout << \"OK\";"));
    ASSERT_FALSE(Contains(actual, "cout << \"Turbo:"));
}

TEST(SourceDocument, RejectsUnbalancedBraces) {
    const turboai::SourceValidationResult result = turboai::SourceDocument::Validate(
        "#include<iostream.h>\nvoid main() { cout << 1; \n");
    ASSERT_FALSE(result.valid);
    ASSERT_EQ(result.message, std::string("Unbalanced braces."));
}

TEST(SourceDocument, ReplacesSameFileAndCreatesBackup) {
    const std::wstring path = TestSourcePath();
    WriteFile(path, "#include<iostream.h>\nvoid main() {}\n");

    const turboai::AppliedRevision applied = turboai::SourceDocument::ApplyRevision(
        path, "#include<iostream.h>\nvoid main() { cout << 1; }\n", "Added output");

    ASSERT_TRUE(applied.applied);
    ASSERT_TRUE(GetFileAttributesW(applied.backupPath.c_str()) != INVALID_FILE_ATTRIBUTES);
    ASSERT_TRUE(Contains(ReadFile(path), "// Turbo: Added output"));

    DeleteFileW(path.c_str());
    DeleteFileW(applied.backupPath.c_str());
}

TEST(SourceDocument, AppendsCompilerSafeTurboComment) {
    const std::string source = "#include<iostream.h>\nvoid main() {}\n";
    const std::string result = turboai::SourceDocument::PrepareTurboComment(source, "cout << 1;");
    ASSERT_TRUE(Contains(result, "void main() {}"));
    ASSERT_TRUE(Contains(result, "/* ===== Turbo =====\ncout << 1;\n===== Turbo ===== */"));
}

TEST(SourceDocument, ReplacesOnlyPreviousTurboComment) {
    const std::string source =
        "#include<iostream.h>\nvoid main() {}\n/* ===== Turbo =====\nold\n===== Turbo ===== */\n";
    const std::string result = turboai::SourceDocument::PrepareTurboComment(source, "new");
    ASSERT_FALSE(Contains(result, "\nold\n"));
    ASSERT_TRUE(Contains(result, "\nnew\n"));
    ASSERT_TRUE(Contains(result, "void main() {}"));
}

TEST(SourceDocument, EscapesCommentTerminatorInsideTurboReply) {
    const std::string result = turboai::SourceDocument::PrepareTurboComment(
        "void main() {}\n", "/* example */");
    ASSERT_TRUE(Contains(result, "/* example * /"));
}
