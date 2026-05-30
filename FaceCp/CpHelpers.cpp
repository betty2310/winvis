#include "CpHelpers.h"

#include <ntsecapi.h>
#define SECURITY_WIN32
#include <security.h>
#include <shlwapi.h>

namespace
{
    void LsaInitString(LSA_STRING* destination, const char* source)
    {
        const size_t length = strlen(source);
        destination->Length = static_cast<USHORT>(length);
        destination->MaximumLength = static_cast<USHORT>(length + 1);
        destination->Buffer = const_cast<PCHAR>(source);
    }
}

HRESULT RetrieveNegotiateAuthPackage(ULONG* pulAuthPackage)
{
    HANDLE hLsa = nullptr;
    NTSTATUS status = LsaConnectUntrusted(&hLsa);
    if (!SUCCEEDED(HRESULT_FROM_NT(status)))
    {
        return HRESULT_FROM_NT(status);
    }

    ULONG ulAuthPackage = 0;
    LSA_STRING negotiateName;
    LsaInitString(&negotiateName, NEGOSSP_NAME_A);

    status = LsaLookupAuthenticationPackage(hLsa, &negotiateName, &ulAuthPackage);

    HRESULT hr;
    if (SUCCEEDED(HRESULT_FROM_NT(status)))
    {
        *pulAuthPackage = ulAuthPackage;
        hr = S_OK;
    }
    else
    {
        hr = HRESULT_FROM_NT(status);
    }

    LsaDeregisterLogonProcess(hLsa);
    return hr;
}

HRESULT FieldDescriptorCoAllocCopy(const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR& rcpfd,
                                   CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd)
{
    HRESULT hr;
    auto* pcpfd = static_cast<CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR*>(
        CoTaskMemAlloc(sizeof(CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR)));
    if (pcpfd)
    {
        pcpfd->dwFieldID = rcpfd.dwFieldID;
        pcpfd->cpft = rcpfd.cpft;
        if (rcpfd.pszLabel)
        {
            hr = SHStrDupW(rcpfd.pszLabel, &pcpfd->pszLabel);
        }
        else
        {
            pcpfd->pszLabel = nullptr;
            hr = S_OK;
        }
    }
    else
    {
        hr = E_OUTOFMEMORY;
    }

    if (SUCCEEDED(hr))
    {
        *ppcpfd = pcpfd;
    }
    else
    {
        CoTaskMemFree(pcpfd);
        *ppcpfd = nullptr;
    }
    return hr;
}

HRESULT FieldDescriptorCopy(const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR& rcpfd,
                            CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* pcpfd)
{
    HRESULT hr;
    CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR cpfd;
    cpfd.dwFieldID = rcpfd.dwFieldID;
    cpfd.cpft = rcpfd.cpft;

    if (rcpfd.pszLabel)
    {
        hr = SHStrDupW(rcpfd.pszLabel, &cpfd.pszLabel);
    }
    else
    {
        cpfd.pszLabel = nullptr;
        hr = S_OK;
    }

    if (SUCCEEDED(hr))
    {
        *pcpfd = cpfd;
    }
    return hr;
}
