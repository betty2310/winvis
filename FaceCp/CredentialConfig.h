#pragma once

#include <string>

// The credential FaceCp replays on a successful face match.
struct FaceCpConfig
{
    std::wstring username; // e.g. ".\\TestUser" for a local account
    std::wstring password;
};

// Reads the credential from %ProgramData%\FaceAuth\config.ini, section
// [Account], keys Username and Password.
//
// POC ONLY: in the final architecture the credential arrives from the Face Auth
// Service over the named pipe and no secret lives in the CP (see ADR 0001). This
// local-config read is the stand-in for the no-IPC build step, so the logon path
// can be proven before the service exists.
//
// Returns true only when a non-empty username was found.
bool LoadFaceCpConfig(FaceCpConfig* out);
