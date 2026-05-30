#pragma once

#include <windows.h>
#include <credentialprovider.h>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "Fields.h"

class CFaceProvider;

// CFaceCredential is the single face tile: it owns the "Login with Face" command
// link, the status line, the async trigger, and serialization. A click fires the
// Match Verdict request on a background thread and returns immediately (the UI
// thread is never blocked on the ~1-2s capture); when the verdict arrives it asks
// the provider to auto-logon and GetSerialization replays the returned credential.
class CFaceCredential : public ICredentialProviderCredential
{
public:
    // IUnknown
    IFACEMETHODIMP_(ULONG) AddRef() { return ++_cRef; }
    IFACEMETHODIMP_(ULONG) Release()
    {
        const LONG cRef = --_cRef;
        if (!cRef)
        {
            delete this;
        }
        return cRef;
    }
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv);

    // ICredentialProviderCredential
    IFACEMETHODIMP Advise(ICredentialProviderCredentialEvents* pcpce);
    IFACEMETHODIMP UnAdvise();
    IFACEMETHODIMP SetSelected(BOOL* pbAutoLogon);
    IFACEMETHODIMP SetDeselected();
    IFACEMETHODIMP GetFieldState(DWORD dwFieldID,
                                 CREDENTIAL_PROVIDER_FIELD_STATE* pcpfs,
                                 CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE* pcpfis);
    IFACEMETHODIMP GetStringValue(DWORD dwFieldID, PWSTR* ppwsz);
    IFACEMETHODIMP GetBitmapValue(DWORD dwFieldID, HBITMAP* phbmp);
    IFACEMETHODIMP GetCheckboxValue(DWORD dwFieldID, BOOL* pbChecked, PWSTR* ppwszLabel);
    IFACEMETHODIMP GetComboBoxValueCount(DWORD dwFieldID, DWORD* pcItems, DWORD* pdwSelectedItem);
    IFACEMETHODIMP GetComboBoxValueAt(DWORD dwFieldID, DWORD dwItem, PWSTR* ppwszItem);
    IFACEMETHODIMP GetSubmitButtonValue(DWORD dwFieldID, DWORD* pdwAdjacentTo);
    IFACEMETHODIMP SetStringValue(DWORD dwFieldID, PCWSTR pwz);
    IFACEMETHODIMP SetCheckboxValue(DWORD dwFieldID, BOOL bChecked);
    IFACEMETHODIMP SetComboBoxSelectedValue(DWORD dwFieldID, DWORD dwSelectedItem);
    IFACEMETHODIMP CommandLinkClicked(DWORD dwFieldID);
    IFACEMETHODIMP GetSerialization(CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE* pcpgsr,
                                    CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs,
                                    PWSTR* ppwszOptionalStatusText,
                                    CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon);
    IFACEMETHODIMP ReportResult(NTSTATUS ntsStatus, NTSTATUS ntsSubstatus,
                                PWSTR* ppwszOptionalStatusText,
                                CREDENTIAL_PROVIDER_STATUS_ICON* pcpsiOptionalStatusIcon);

    HRESULT Initialize(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus,
                       const CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* rgcpfd,
                       const FIELD_STATE_PAIR* rgfsp,
                       CFaceProvider* provider);

    // True once a verdict has armed a logon; read by the provider in GetCredentialCount.
    bool WantsAutoLogon() const { return _fReadyToLogon.load(); }

    CFaceCredential();
    virtual ~CFaceCredential();

private:
    HRESULT SetStatusText(PCWSTR text);
    void RunVerdict(); // background worker: request verdict -> arm logon or show error

    LONG _cRef;
    CREDENTIAL_PROVIDER_USAGE_SCENARIO _cpus;
    CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR _rgFieldDescriptors[FFI_NUM_FIELDS];
    FIELD_STATE_PAIR _rgFieldStatePairs[FFI_NUM_FIELDS];
    PWSTR _rgFieldStrings[FFI_NUM_FIELDS];
    ICredentialProviderCredentialEvents* _pcpce;
    CFaceProvider* _pProvider; // weak: the provider owns this credential

    std::atomic<bool> _fReadyToLogon{false};
    std::atomic<bool> _isChecking{false};
    std::mutex _credentialLock;        // guards the resolved credential below
    std::wstring _username;
    std::wstring _password;
    std::thread _worker;
};
