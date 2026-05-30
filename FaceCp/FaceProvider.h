#pragma once

#include <windows.h>
#include <credentialprovider.h>

class CFaceCredential;

// CFaceProvider decides which tiles LogonUI shows. It accepts only the logon and
// unlock scenarios and enumerates a single face tile for each.
class CFaceProvider : public ICredentialProvider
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

    // ICredentialProvider
    IFACEMETHODIMP SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO cpus, DWORD dwFlags);
    IFACEMETHODIMP SetSerialization(const CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION* pcpcs);
    IFACEMETHODIMP Advise(ICredentialProviderEvents* pcpe, UINT_PTR upAdviseContext);
    IFACEMETHODIMP UnAdvise();
    IFACEMETHODIMP GetFieldDescriptorCount(DWORD* pdwCount);
    IFACEMETHODIMP GetFieldDescriptorAt(DWORD dwIndex, CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** ppcpfd);
    IFACEMETHODIMP GetCredentialCount(DWORD* pdwCount, DWORD* pdwDefault, BOOL* pbAutoLogonWithDefault);
    IFACEMETHODIMP GetCredentialAt(DWORD dwIndex, ICredentialProviderCredential** ppcpc);

    // Called by the credential when the user presses "Login with Face": raises
    // CredentialsChanged so LogonUI re-queries and auto-submits the tile.
    void RequestAutoLogon();

    CFaceProvider();
    virtual ~CFaceProvider();

private:
    HRESULT CreateCredentialIfNeeded();
    void ReleaseEvents();

    LONG _cRef;
    CREDENTIAL_PROVIDER_USAGE_SCENARIO _cpus;
    CFaceCredential* _pCredential;
    ICredentialProviderEvents* _pcpe;
    UINT_PTR _upAdviseContext;
};

// Class-factory entry point used by DllGetClassObject.
HRESULT FaceProvider_CreateInstance(REFIID riid, void** ppv);
