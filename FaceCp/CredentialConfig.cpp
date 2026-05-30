#include "CredentialConfig.h"

#include <windows.h>

namespace
{
    std::wstring ReadIniString(const wchar_t* section, const wchar_t* key, const wchar_t* path)
    {
        wchar_t buffer[512] = {};
        const DWORD count = GetPrivateProfileStringW(section, key, L"", buffer,
                                                     static_cast<DWORD>(std::size(buffer)), path);
        return std::wstring(buffer, count);
    }
}

bool LoadFaceCpConfig(FaceCpConfig* out)
{
    if (!out)
    {
        return false;
    }

    wchar_t path[MAX_PATH] = {};
    if (ExpandEnvironmentStringsW(L"%ProgramData%\\FaceAuth\\config.ini", path,
                                  static_cast<DWORD>(std::size(path))) == 0)
    {
        return false;
    }

    out->username = ReadIniString(L"Account", L"Username", path);
    out->password = ReadIniString(L"Account", L"Password", path);

    return !out->username.empty();
}
