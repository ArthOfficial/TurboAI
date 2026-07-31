#include "TestHarness.h"

#include "ai/GeminiProtocol.h"

TEST(GeminiProtocol, ReadsNormalCandidateAndCommentMarker) {
    const std::string body =
        "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":"
        "\"TURBO_DESTINATION: COMMENT\\n#include<iostream.h>\\n#include<conio.h>\\nvoid main()\\n{\\nclrscr();\\n}\"}]}}]}";
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(body);
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Comment);
    ASSERT_EQ(reply.text, std::string("#include<iostream.h>\n#include<conio.h>\nvoid main()\n{\nclrscr();\n}"));
}

TEST(GeminiProtocol, DecodesUnicodeEscapesInCode) {
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(
        "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":"
        "\"TURBO_DESTINATION: COMMENT\\n#include\\u003ciostream.h\\u003e\\n#include\\u003cconio.h\\u003e\\nvoid main()\\n{\\nclrscr();\\n}\"}]}}]}");
    ASSERT_TRUE(reply.valid);
    ASSERT_TRUE(reply.text.find("#include<iostream.h>") == 0);
    ASSERT_TRUE(reply.text.find("u003c") == std::string::npos);
}

TEST(GeminiProtocol, PreservesEveryEscapedCodeCharacterAndIndentation) {
    const std::string body = R"json({"candidates":[{"content":{"parts":[{"text":"TURBO_DESTINATION: COMMENT\n#include\u003ciostream.h\u003e\n#include\u003cconio.h\u003e\nvoid main()\n{\n\tclrscr();\n\tint input = 5;\n\tint\u0026 value = input;\n\tcin \u003e\u003e value;\n\tif (value \u0026\u0026 value \u003e 0)\n\t{\n\t\tcout \u003c\u003c \"C:\\\\Turbo\"; \/\/ comment\n\t}\n}"}]}}]})json";
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(body);
    ASSERT_TRUE(reply.valid);
    ASSERT_TRUE(reply.text.find("#include<iostream.h>") == 0);
    ASSERT_TRUE(reply.text.find("int& value = input;") != std::string::npos);
    ASSERT_TRUE(reply.text.find("cin >> value;") != std::string::npos);
    ASSERT_TRUE(reply.text.find("value && value > 0") != std::string::npos);
    ASSERT_TRUE(reply.text.find("cout << \"C:\\\\Turbo\"; // comment") != std::string::npos);
    ASSERT_TRUE(reply.text.find("\n\tclrscr();") != std::string::npos);
    ASSERT_TRUE(reply.text.find("\n\t\tcout") != std::string::npos);
}

TEST(GeminiProtocol, KeepsOnlyTurboCodeFromMarkdownReply) {
    const turboai::GeminiReply reply = turboai::InterpretTurboText(
        "TURBO_DESTINATION: COMMENT\nHere is the code:\n```cpp\n#include<iostream.h>\n#include<conio.h>\nvoid main()\n{\nclrscr();\n}\n```\nExtra words");
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.text, std::string("#include<iostream.h>\n#include<conio.h>\nvoid main()\n{\nclrscr();\n}"));
}

TEST(GeminiProtocol, RejectsCommentWithoutRequiredTurboProgramStart) {
    const turboai::GeminiReply reply = turboai::InterpretTurboText(
        "TURBO_DESTINATION: COMMENT\nHere is an explanation only.");
    ASSERT_FALSE(reply.valid);
    ASSERT_TRUE(reply.error.find(L"Turbo C++") != std::wstring::npos);
}

TEST(GeminiProtocol, DefaultsUnknownMarkerToResponse) {
    const turboai::GeminiReply reply =
        turboai::InterpretTurboText("TURBO_DESTINATION: UNKNOWN\nExplain this.");
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Response);
    ASSERT_EQ(reply.text, std::string("TURBO_DESTINATION: UNKNOWN\nExplain this."));
}

TEST(GeminiProtocol, KeepsNormalExplanationWithoutMarker) {
    const turboai::GeminiReply reply =
        turboai::InterpretTurboText("This loop reads one number at a time.");
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Response);
    ASSERT_EQ(reply.text, std::string("This loop reads one number at a time."));
}

TEST(GeminiProtocol, ExplainsQuotaFailure) {
    const std::wstring message = turboai::DescribeGeminiHttpFailure(429, "");
    ASSERT_TRUE(message.find(L"quota") != std::wstring::npos);
}

TEST(GeminiProtocol, ExtractsSafeApiErrorDetail) {
    const std::wstring message = turboai::DescribeGeminiHttpFailure(
        403, "{\"error\":{\"message\":\"API key not valid\"}}");
    ASSERT_TRUE(message.find(L"API key not valid") != std::wstring::npos);
}
