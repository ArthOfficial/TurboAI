#include "TestHarness.h"

#include "ai/GeminiProtocol.h"

TEST(GeminiProtocol, ReadsNormalCandidateAndCommentMarker) {
    const std::string body =
        "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":"
        "\"TURBO_DESTINATION: COMMENT\\ncout << 1;\"}]}}]}";
    const turboai::GeminiReply reply = turboai::ParseGeminiReply(body);
    ASSERT_TRUE(reply.valid);
    ASSERT_EQ(reply.destination, turboai::ReplyDestination::Comment);
    ASSERT_EQ(reply.text, std::string("cout << 1;"));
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
