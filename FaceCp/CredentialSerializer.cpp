#include "CredentialSerializer.h"

#include <windows.h>
#include <ntsecapi.h>

namespace facecp
{
    namespace
    {
        // Appends s at `cursor` within an already-sized buffer and points `field`
        // at it with a self-relative offset (Buffer holds the byte offset from the
        // buffer start, not an absolute address). `field` must live inside
        // `buffer`, which must not be resized while packing.
        void PackField(std::vector<unsigned char>& buffer, size_t& cursor,
                       UNICODE_STRING& field, const std::wstring& s)
        {
            const auto bytes = static_cast<USHORT>(s.size() * sizeof(wchar_t));
            field.Length = bytes;
            field.MaximumLength = bytes;
            field.Buffer = reinterpret_cast<PWSTR>(cursor);
            if (bytes != 0)
            {
                memcpy(buffer.data() + cursor, s.data(), bytes);
            }
            cursor += bytes;
        }
    }

    std::vector<unsigned char> Serialize(const std::wstring& username,
                                         const std::wstring& password,
                                         LogonScenario scenario)
    {
        // Split a "DOMAIN\\user" username; a bare username has no domain.
        std::wstring domain;
        std::wstring user = username;
        if (const size_t slash = username.find(L'\\'); slash != std::wstring::npos)
        {
            domain = username.substr(0, slash);
            user = username.substr(slash + 1);
        }

        const size_t total = sizeof(KERB_INTERACTIVE_UNLOCK_LOGON) +
                              (domain.size() + user.size() + password.size()) * sizeof(wchar_t);
        std::vector<unsigned char> buffer(total, 0);

        auto* unlockLogon = reinterpret_cast<KERB_INTERACTIVE_UNLOCK_LOGON*>(buffer.data());
        unlockLogon->Logon.MessageType =
            scenario == LogonScenario::Unlock ? KerbWorkstationUnlockLogon : KerbInteractiveLogon;

        size_t cursor = sizeof(KERB_INTERACTIVE_UNLOCK_LOGON);
        PackField(buffer, cursor, unlockLogon->Logon.LogonDomainName, domain);
        PackField(buffer, cursor, unlockLogon->Logon.UserName, user);
        PackField(buffer, cursor, unlockLogon->Logon.Password, password);

        return buffer;
    }
}
