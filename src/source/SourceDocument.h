#pragma once

#include <string>

namespace turboai {

struct SourceValidationResult {
    bool valid;
    std::string message;
};

struct AppliedRevision {
    bool applied;
    std::wstring backupPath;
    std::wstring error;
};

class SourceDocument {
public:
    static SourceValidationResult Validate(const std::string& source);
    static std::string PrepareEditedSource(const std::string& source, const std::string& status);
    static AppliedRevision ApplyRevision(const std::wstring& sourcePath, const std::string& source,
                                         const std::string& status);
};

}  // namespace turboai
