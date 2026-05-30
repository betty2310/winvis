#pragma once

#include <string>
#include <vector>

namespace facecp
{
    // Which logon surface the credential targets. Drives the KERB MessageType:
    //   Logon  -> KerbInteractiveLogon
    //   Unlock -> KerbWorkstationUnlockLogon
    enum class LogonScenario
    {
        Logon,
        Unlock,
    };

    // Packs a username/password into a KERB_INTERACTIVE_UNLOCK_LOGON blob whose
    // embedded UNICODE_STRINGs use self-relative offsets (a byte offset from the
    // start of the buffer rather than an absolute pointer) -- the form LSA
    // expects in a credential-provider serialization.
    //
    // A "DOMAIN\\user" username is split into LogonDomainName + UserName; a bare
    // username yields an empty LogonDomainName.
    //
    // The returned buffer is self-contained: every string offset is relative to
    // its own start, so it stays valid when copied (e.g. into a CoTaskMemAlloc
    // block handed to LogonUI).
    std::vector<unsigned char> Serialize(const std::wstring& username,
                                         const std::wstring& password,
                                         LogonScenario scenario = LogonScenario::Logon);
}
