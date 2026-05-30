// Behavior tests for the Credential Serializer.
//
// These are the "known-vector" tests the PRD calls for: given a known
// username/password, the packed KERB_INTERACTIVE_UNLOCK_LOGON must decode back
// to the expected fields. The serializer is security-critical and finicky, so
// it is verified through its observable output -- the bytes it produces -- not
// its internals.
#include <gtest/gtest.h>

#include <windows.h>
#include <ntsecapi.h>

#include "CredentialSerializer.h"

using facecp::LogonScenario;
using facecp::Serialize;

namespace
{
    // Resolves a packed UNICODE_STRING the way LSA does: its Buffer holds a byte
    // offset from the start of the serialization, and Length is in bytes.
    std::wstring DecodeField(const std::vector<unsigned char>& buffer, const UNICODE_STRING& field)
    {
        const size_t offset = reinterpret_cast<uintptr_t>(field.Buffer);
        const size_t chars = field.Length / sizeof(wchar_t);
        const auto* chars_begin = reinterpret_cast<const wchar_t*>(buffer.data() + offset);
        return std::wstring(chars_begin, chars);
    }
}

TEST(CredentialSerializer, ProducesKerbInteractiveLogonForLogonScenario)
{
    const auto buf = Serialize(L"alice", L"s3cret", LogonScenario::Logon);

    ASSERT_GE(buf.size(), sizeof(KERB_INTERACTIVE_UNLOCK_LOGON));
    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(kiul->Logon.MessageType, KerbInteractiveLogon);
}

TEST(CredentialSerializer, PacksUserNameAsSelfRelativeString)
{
    const auto buf = Serialize(L"alice", L"s3cret", LogonScenario::Logon);

    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(DecodeField(buf, kiul->Logon.UserName), L"alice");
}

TEST(CredentialSerializer, PacksPasswordAsSelfRelativeString)
{
    const auto buf = Serialize(L"alice", L"s3cret", LogonScenario::Logon);

    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(DecodeField(buf, kiul->Logon.Password), L"s3cret");
}

TEST(CredentialSerializer, SplitsDomainQualifiedUsername)
{
    const auto buf = Serialize(L"CORP\\alice", L"s3cret");

    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(DecodeField(buf, kiul->Logon.LogonDomainName), L"CORP");
    EXPECT_EQ(DecodeField(buf, kiul->Logon.UserName), L"alice");
}

TEST(CredentialSerializer, BareUsernameHasEmptyDomain)
{
    const auto buf = Serialize(L"alice", L"s3cret");

    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(kiul->Logon.LogonDomainName.Length, 0);
    EXPECT_EQ(DecodeField(buf, kiul->Logon.UserName), L"alice");
}

TEST(CredentialSerializer, ProducesWorkstationUnlockLogonForUnlockScenario)
{
    const auto buf = Serialize(L"alice", L"s3cret", LogonScenario::Unlock);

    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());
    EXPECT_EQ(kiul->Logon.MessageType, KerbWorkstationUnlockLogon);
}

TEST(CredentialSerializer, ProducesTightInBoundsBuffer)
{
    const auto buf = Serialize(L"CORP\\alice", L"s3cret");
    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(buf.data());

    // Exactly the struct plus the three payloads -- no slack, no overflow.
    const size_t expected = sizeof(KERB_INTERACTIVE_UNLOCK_LOGON) +
                            (4 /*CORP*/ + 5 /*alice*/ + 6 /*s3cret*/) * sizeof(wchar_t);
    EXPECT_EQ(buf.size(), expected);

    for (const auto* field : {&kiul->Logon.LogonDomainName, &kiul->Logon.UserName, &kiul->Logon.Password})
    {
        EXPECT_EQ(field->MaximumLength, field->Length);
        const size_t offset = reinterpret_cast<uintptr_t>(field->Buffer);
        EXPECT_GE(offset, sizeof(KERB_INTERACTIVE_UNLOCK_LOGON)); // strings sit after the struct
        EXPECT_LE(offset + field->Length, buf.size());            // and never run past the end
    }
}

TEST(CredentialSerializer, OffsetsSurviveCopyToAnotherBuffer)
{
    const auto buf = Serialize(L"alice", L"s3cret");

    // The COM layer copies this blob into a CoTaskMemAlloc block for LogonUI;
    // self-relative offsets must keep decoding after the move.
    const std::vector<unsigned char> moved = buf;
    const auto* kiul = reinterpret_cast<const KERB_INTERACTIVE_UNLOCK_LOGON*>(moved.data());
    EXPECT_EQ(DecodeField(moved, kiul->Logon.UserName), L"alice");
    EXPECT_EQ(DecodeField(moved, kiul->Logon.Password), L"s3cret");
}
