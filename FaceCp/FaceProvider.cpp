#include "FaceProvider.h"
#include "FaceCredential.h"

#include <new>
#include <shlwapi.h>

#include "CpHelpers.h"
#include "Dll.h"
#include "Fields.h"

CFaceProvider::CFaceProvider()
    : _cRef(1), _cpus(CPUS_INVALID), _pCredential(nullptr), _pcpe(nullptr), _upAdviseContext(0)
{
    DllAddRef();
}

CFaceProvider::~CFaceProvider()
{
    if (_pCredential)
    {
        _pCredential->Release();
    }
    ReleaseEvents();
    DllRelease();
}

void CFaceProvider::ReleaseEvents()
{
    if (_pcpe)
    {
        _pcpe->Release();
        _pcpe = nullptr;
    }
    _upAdviseContext = 0;
}

IFACEMETHODIMP CFaceProvider::QueryInterface(REFIID riid, void** ppv)
{
    static const QITAB qit[] =
    {
        QITABENT(CFaceProvider, ICredentialProvider),
        {0},
    };
    return QISearch(this, qit, riid, ppv);
}

// We support only the logon and unlock scenarios; everything else is declined.
IFACEMETHODIMP CFaceProvider::SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, DWORD /*dwFlags*/)
{
    switch (cpus)
    {
    case CPUS_LOGON:
    case CPUS_UNLOCK_WORKSTATION:
        _cpus = cpus;
        return CreateCredentialIfNeeded();

    case CPUS_CREDUI:
    case CPUS_CHANGE_PASSWORD:
        return E_NOTIMPL;

    default:
        return E_INVALIDARG;
    }
}

IFACEMETHODIMP CFaceProvider::SetSerialization(const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION*)
{
    // The POC does not prepopulate tiles from a remote serialization.
    return E_NOTIMPL;
}

IFACEMETHODIMP CFaceProvider::Advise(ICredentialProviderEvents* pcpe, UINT_PTR upAdviseContext)
{
    ReleaseEvents();
    if (pcpe)
    {
        _pcpe = pcpe;
        _pcpe->AddRef();
        _upAdviseContext = upAdviseContext;
    }
    return S_OK;
}

IFACEMETHODIMP CFaceProvider::UnAdvise()
{
    ReleaseEvents();
    return S_OK;
}

IFACEMETHODIMP CFaceProvider::GetFieldDescriptorCount(DWORD* pdwCount)
{
    *pdwCount = FFI_NUM_FIELDS;
    return S_OK;
}

IFACEMETHODIMP CFaceProvider::GetFieldDescriptorAt(DWORD dwIndex,
                                                   CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd)
{
    if (dwIndex < FFI_NUM_FIELDS && ppcpfd)
    {
        return FieldDescriptorCoAllocCopy(s_rgCredProvFieldDescriptors[dwIndex], ppcpfd);
    }
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceProvider::GetCredentialCount(DWORD* pdwCount, DWORD* pdwDefault,
                                                 BOOL* pbAutoLogonWithDefault)
{
    *pdwCount = _pCredential ? 1 : 0;
    *pdwDefault = CREDENTIAL_PROVIDER_NO_DEFAULT;
    *pbAutoLogonWithDefault = FALSE;

    // Once the user has pressed the command link, make our tile the default and
    // tell LogonUI to submit it without further interaction.
    if (_pCredential && _pCredential->WantsAutoLogon())
    {
        *pdwDefault = 0;
        *pbAutoLogonWithDefault = TRUE;
    }
    return S_OK;
}

IFACEMETHODIMP CFaceProvider::GetCredentialAt(DWORD dwIndex, ICredentialProviderCredential** ppcpc)
{
    if (dwIndex == 0 && _pCredential && ppcpc)
    {
        return _pCredential->QueryInterface(IID_ICredentialProviderCredential,
                                            reinterpret_cast<void**>(ppcpc));
    }
    return E_INVALIDARG;
}

void CFaceProvider::RequestAutoLogon()
{
    if (_pcpe)
    {
        _pcpe->CredentialsChanged(_upAdviseContext);
    }
}

HRESULT CFaceProvider::CreateCredentialIfNeeded()
{
    if (_pCredential)
    {
        return S_OK;
    }

    auto* credential = new (std::nothrow) CFaceCredential();
    if (!credential)
    {
        return E_OUTOFMEMORY;
    }

    const HRESULT hr = credential->Initialize(_cpus, s_rgCredProvFieldDescriptors,
                                              s_rgFieldStatePairs, this);
    if (SUCCEEDED(hr))
    {
        _pCredential = credential;
    }
    else
    {
        credential->Release();
    }
    return hr;
}

HRESULT FaceProvider_CreateInstance(REFIID riid, void** ppv)
{
    auto* provider = new (std::nothrow) CFaceProvider();
    if (!provider)
    {
        return E_OUTOFMEMORY;
    }
    const HRESULT hr = provider->QueryInterface(riid, ppv);
    provider->Release();
    return hr;
}
