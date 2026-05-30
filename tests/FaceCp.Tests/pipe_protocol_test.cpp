// Round-trip and rejection tests for the C++ Pipe Protocol codec.
//
// This locks the cross-language wire contract from the C++ side: a request or
// response object must encode and decode back to an equal value, and any
// malformed frame must be rejected rather than silently accepted (a forged or
// truncated message must never produce a usable Match Verdict).
#include <gtest/gtest.h>

#include "PipeProtocol.h"

using facecp::DecodeRequest;
using facecp::DecodeResponse;
using facecp::EncodeRequest;
using facecp::EncodeResponse;
using facecp::Request;
using facecp::Response;
using facecp::Scenario;

namespace
{
    // Wraps a raw JSON string in the 4-byte little-endian length prefix, so tests
    // can hand the decoders deliberately malformed payloads.
    std::vector<uint8_t> FrameJson(const std::string& json)
    {
        const auto length = static_cast<uint32_t>(json.size());
        std::vector<uint8_t> frame{
            static_cast<uint8_t>(length & 0xFF),
            static_cast<uint8_t>((length >> 8) & 0xFF),
            static_cast<uint8_t>((length >> 16) & 0xFF),
            static_cast<uint8_t>((length >> 24) & 0xFF),
        };
        frame.insert(frame.end(), json.begin(), json.end());
        return frame;
    }
}

TEST(PipeProtocol, RequestRoundTripsLogonScenario)
{
    Request request;
    request.scenario = Scenario::Logon;

    const auto decoded = DecodeRequest(EncodeRequest(request));

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->scenario, Scenario::Logon);
}

TEST(PipeProtocol, RequestRoundTripsUnlockTargetUser)
{
    Request request;
    request.scenario = Scenario::Unlock;
    request.targetUser = L"CORP\\alice";

    const auto decoded = DecodeRequest(EncodeRequest(request));

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->scenario, Scenario::Unlock);
    EXPECT_EQ(decoded->targetUser, L"CORP\\alice");
}

TEST(PipeProtocol, ResponseRoundTripsSuccessCredential)
{
    Response response;
    response.ok = true;
    response.username = L"alice";
    response.password = L"s3cret";

    const auto decoded = DecodeResponse(EncodeResponse(response));

    ASSERT_TRUE(decoded.has_value());
    EXPECT_TRUE(decoded->ok);
    EXPECT_EQ(decoded->username, L"alice");
    EXPECT_EQ(decoded->password, L"s3cret");
}

TEST(PipeProtocol, ResponseRoundTripsFailureReason)
{
    Response response;
    response.ok = false;
    response.reason = L"No match";

    const auto decoded = DecodeResponse(EncodeResponse(response));

    ASSERT_TRUE(decoded.has_value());
    EXPECT_FALSE(decoded->ok);
    EXPECT_EQ(decoded->reason, L"No match");
    EXPECT_TRUE(decoded->username.empty());
    EXPECT_TRUE(decoded->password.empty());
}

TEST(PipeProtocol, RoundTripsNonAsciiStrings)
{
    // Vietnamese diacritics must survive the UTF-8 wire (this is a Vietnam-CID
    // project). Built from explicit code points so the test does not depend on
    // how the compiler reads this source file's encoding.
    //   name   -> "Dang Thi", secret -> "mat-khau"  (each with tone marks)
    const std::wstring name{L'\x0110', L'\x1EB7', L'n', L'g', L' ', L'T', L'h', L'\x1ECB'};
    const std::wstring secret{L'm', L'\x1EAD', L't', L'-', L'k', L'h', L'\x1EA9', L'u'};

    Response response;
    response.ok = true;
    response.username = name;
    response.password = secret;

    const auto decoded = DecodeResponse(EncodeResponse(response));

    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->username, name);
    EXPECT_EQ(decoded->password, secret);
}

TEST(PipeProtocol, DecodeRejectsBufferShorterThanLengthPrefix)
{
    const std::vector<uint8_t> tooShort{0x01, 0x02};

    EXPECT_FALSE(DecodeRequest(tooShort).has_value());
    EXPECT_FALSE(DecodeResponse(tooShort).has_value());
}

TEST(PipeProtocol, DecodeRejectsTruncatedPayload)
{
    // Prefix claims 20 bytes; only 2 are present.
    const std::vector<uint8_t> truncated{20, 0, 0, 0, 'a', 'b'};

    EXPECT_FALSE(DecodeRequest(truncated).has_value());
    EXPECT_FALSE(DecodeResponse(truncated).has_value());
}

TEST(PipeProtocol, DecodeRejectsInvalidJson)
{
    const auto frame = FrameJson("this is not json");

    EXPECT_FALSE(DecodeRequest(frame).has_value());
    EXPECT_FALSE(DecodeResponse(frame).has_value());
}

TEST(PipeProtocol, DecodeRequestRejectsUnknownScenario)
{
    const auto frame = FrameJson(R"({"scenario":"banana"})");

    EXPECT_FALSE(DecodeRequest(frame).has_value());
}
