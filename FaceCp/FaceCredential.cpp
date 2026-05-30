#ifndef WIN32_NO_STATUS
#include <ntstatus.h>
#define WIN32_NO_STATUS
#endif

#include "FaceCredential.h"
#include "FaceProvider.h"

#include <unknwn.h>
#include <shlwapi.h>
#include <vector>

#include "CpHelpers.h"
#include "CredentialConfig.h"
#include "CredentialSerializer.h"
#include "Dll.h"
#include "Guid.h"
#include "PipeClient.h"

CFaceCredential::CFaceCredential()
    : _cRef(1), _cpus(CPUS_LOGON), _pcpce(nullptr), _pProvider(nullptr)
{
    DllAddRef();
    ZeroMemory(_rgFieldDescriptors, sizeof(_rgFieldDescriptors));
    ZeroMemory(_rgFieldStatePairs, sizeof(_rgFieldStatePairs));
    ZeroMemory(_rgFieldStrings, sizeof(_rgFieldStrings));
}

CFaceCredential::~CFaceCredential()
{
    if (_worker.joinable())
    {
        _worker.join();
    }
    for (int i = 0; i < FFI_NUM_FIELDS; i++)
    {
        CoTaskMemFree(_rgFieldStrings[i]);
        CoTaskMemFree(_rgFieldDescriptors[i].pszLabel);
    }
    DllRelease();
}

IFACEMETHODIMP CFaceCredential::QueryInterface(REFIID riid, void** ppv)
{
    static const QITAB qit[] =
    {
        QITABENT(CFaceCredential, ICredentialProviderCredential),
        {0},
    };
    return QISearch(this, qit, riid, ppv);
}

HRESULT CFaceCredential::Initialize(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus,
                                    const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* rgcpfd,
                                    const FIELD_STATE_PAIR* rgfsp,
                                    CFaceProvider* provider)
{
    HRESULT hr = S_OK;
    _cpus = cpus;
    _pProvider = provider;

    for (DWORD i = 0; SUCCEEDED(hr) && i < FFI_NUM_FIELDS; i++)
    {
        _rgFieldStatePairs[i] = rgfsp[i];
        hr = FieldDescriptorCopy(rgcpfd[i], &_rgFieldDescriptors[i]);
    }

    if (SUCCEEDED(hr))
    {
        hr = SHStrDupW(L"Face Login", &_rgFieldStrings[FFI_LABEL]);
    }
    if (SUCCEEDED(hr))
    {
        hr = SHStrDupW(L"Login with Face", &_rgFieldStrings[FFI_COMMAND_LINK]);
    }
    if (SUCCEEDED(hr))
    {
        hr = SHStrDupW(L"", &_rgFieldStrings[FFI_STATUS]);
    }
    return hr;
}

IFACEMETHODIMP CFaceCredential::Advise(ICredentialProviderCredentialEvents* pcpce)
{
    if (_pcpce)
    {
        _pcpce->Release();
    }
    _pcpce = pcpce;
    _pcpce->AddRef();
    return S_OK;
}

IFACEMETHODIMP CFaceCredential::UnAdvise()
{
    if (_pcpce)
    {
        _pcpce->Release();
    }
    _pcpce = nullptr;
    return S_OK;
}

IFACEMETHODIMP CFaceCredential::SetSelected(BOOL* pbAutoLogon)
{
    *pbAutoLogon = FALSE;
    return S_OK;
}

IFACEMETHODIMP CFaceCredential::SetDeselected()
{
    _fReadyToLogon.store(false);
    return SetStatusText(L"");
}

IFACEMETHODIMP CFaceCredential::GetFieldState(DWORD dwFieldID,
                                              CREDENTIAL_PROVIDER_FIELD_STATE* pcpfs,
                                              CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE* pcpfis)
{
    if (dwFieldID < FFI_NUM_FIELDS && pcpfs && pcpfis)
    {
        *pcpfs = _rgFieldStatePairs[dwFieldID].cpfs;
        *pcpfis = _rgFieldStatePairs[dwFieldID].cpfis;
        return S_OK;
    }
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceCredential::GetStringValue(DWORD dwFieldID, PWSTR* ppwsz)
{
    if (dwFieldID < FFI_NUM_FIELDS && ppwsz)
    {
        return SHStrDupW(_rgFieldStrings[dwFieldID] ? _rgFieldStrings[dwFieldID] : L"", ppwsz);
    }
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceCredential::GetBitmapValue(DWORD, HBITMAP*)
{
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceCredential::GetSubmitButtonValue(DWORD, DWORD*)
{
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceCredential::SetStringValue(DWORD, PCWSTR)
{
    return E_INVALIDARG;
}

IFACEMETHODIMP CFaceCredential::GetCheckboxValue(DWORD, BOOL*, PWSTR*) { return E_NOTIMPL; }
IFACEMETHODIMP CFaceCredential::GetComboBoxValueCount(DWORD, DWORD*, DWORD*) { return E_NOTIMPL; }
IFACEMETHODIMP CFaceCredential::GetComboBoxValueAt(DWORD, DWORD, PWSTR*) { return E_NOTIMPL; }
IFACEMETHODIMP CFaceCredential::SetCheckboxValue(DWORD, BOOL) { return E_NOTIMPL; }
IFACEMETHODIMP CFaceCredential::SetComboBoxSelectedValue(DWORD, DWORD) { return E_NOTIMPL; }

IFACEMETHODIMP CFaceCredential::CommandLinkClicked(DWORD dwFieldID)
{
    if (dwFieldID != FFI_COMMAND_LINK)
    {
        return E_INVALIDARG;
    }

    // Ignore re-clicks while a verdict is already in flight.
    bool expected = false;
    if (!_isChecking.compare_exchange_strong(expected, true))
    {
        return S_OK;
    }

    _fReadyToLogon.store(false);
    SetStatusText(L"Checking...");

    // Fire the request on a background thread so the UI thread returns at once.
    if (_worker.joinable())
    {
        _worker.join();
    }
    _worker = std::thread(&CFaceCredential::RunVerdict, this);
    return S_OK;
}

void CFaceCredential::RunVerdict()
{
    facecp::Request request;
    request.scenario = (_cpus == CPUS_UNLOCK_WORKSTATION) ? facecp::Scenario::Unlock
                                                          : facecp::Scenario::Logon;

    facecp::Response response;
    const bool transportOk = facecp::RequestVerdict(request, response);

    std::wstring user;
    std::wstring password;
    std::wstring status;
    bool ready = false;

    if (transportOk && response.ok)
    {
        user = response.username;
        password = response.password;
        ready = true;
    }
    else if (transportOk && !response.ok)
    {
        status = response.reason.empty() ? L"Face not recognized." : response.reason;
    }
    else
    {
        // Service unreachable: fall back to the local config (the no-IPC mode) so
        // the tile still works for CP-only testing.
        FaceCpConfig config;
        if (LoadFaceCpConfig(&config))
        {
            user = config.username;
            password = config.password;
            ready = true;
        }
        else
        {
            status = L"Face Auth Service unavailable.";
        }
    }

    {
        std::lock_guard<std::mutex> guard(_credentialLock);
        _username = user;
        _password = password;
    }
    _fReadyToLogon.store(ready);
    _isChecking.store(false);

    if (ready && _pProvider)
    {
        _pProvider->RequestAutoLogon();
    }
    else if (!ready)
    {
        SetStatusText(status.c_str());
    }
}

IFACEMETHODIMP CFaceCredential::GetSerialization(
    CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE* pcpgsr,
    CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs,
    PWSTR* ppwszOptionalStatusText,
    CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon)
{
    *pcpgsr = CPGSR_NO_CREDENTIAL_NOT_FINISHED;
    *ppwszOptionalStatusText = nullptr;
    *pcpsiOptionalStatusIcon = CPSI_NONE;

    if (!_fReadyToLogon.load())
    {
        return S_OK;
    }

    std::wstring user;
    std::wstring password;
    {
        std::lock_guard<std::mutex> guard(_credentialLock);
        user = _username;
        password = _password;
    }

    if (user.empty())
    {
        _fReadyToLogon.store(false);
        SHStrDupW(L"No credential available.", ppwszOptionalStatusText);
        *pcpsiOptionalStatusIcon = CPSI_ERROR;
        return S_OK;
    }

    const auto scenario = (_cpus == CPUS_UNLOCK_WORKSTATION)
                              ? facecp::LogonScenario::Unlock
                              : facecp::LogonScenario::Logon;
    const std::vector<unsigned char> blob = facecp::Serialize(user, password, scenario);

    const DWORD cb = static_cast<DWORD>(blob.size());
    auto* rgb = static_cast<BYTE*>(CoTaskMemAlloc(cb));
    if (!rgb)
    {
        return E_OUTOFMEMORY;
    }
    CopyMemory(rgb, blob.data(), cb);

    ULONG ulAuthPackage = 0;
    const HRESULT hr = RetrieveNegotiateAuthPackage(&ulAuthPackage);
    if (FAILED(hr))
    {
        CoTaskMemFree(rgb);
        return hr;
    }

    pcpcs->ulAuthenticationPackage = ulAuthPackage;
    pcpcs->clsidCredentialProvider = CLSID_FaceCp;
    pcpcs->cbSerialization = cb;
    pcpcs->rgbSerialization = rgb;

    *pcpgsr = CPGSR_RETURN_CREDENTIAL_FINISHED;
    return S_OK;
}

IFACEMETHODIMP CFaceCredential::ReportResult(NTSTATUS ntsStatus, NTSTATUS /*ntsSubstatus*/,
                                             PWSTR* ppwszOptionalStatusText,
                                             CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon)
{
    *ppwszOptionalStatusText = nullptr;
    *pcpsiOptionalStatusIcon = CPSI_NONE;

    _fReadyToLogon.store(false);

    if (FAILED(HRESULT_FROM_NT(ntsStatus)))
    {
        SetStatusText(L"Face sign-in failed. Press the button to try again.");
        SHStrDupW(L"Face sign-in failed.", ppwszOptionalStatusText);
        *pcpsiOptionalStatusIcon = CPSI_ERROR;
    }
    else
    {
        SetStatusText(L"");
    }
    return S_OK;
}

HRESULT CFaceCredential::SetStatusText(PCWSTR text)
{
    PWSTR copy = nullptr;
    const HRESULT hr = SHStrDupW(text, &copy);
    if (SUCCEEDED(hr))
    {
        CoTaskMemFree(_rgFieldStrings[FFI_STATUS]);
        _rgFieldStrings[FFI_STATUS] = copy;
        if (_pcpce)
        {
            _pcpce->SetFieldString(this, FFI_STATUS, _rgFieldStrings[FFI_STATUS]);
        }
    }
    return hr;
}
