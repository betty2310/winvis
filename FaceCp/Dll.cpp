// DLL entry points, class factory, and self-registration for the FaceCp
// credential provider. (Class factory adapted from the Microsoft sample helpers;
// self-registration added per docs/STRUCTURE.md so the provider installs with
// regsvr32 instead of importing a .reg file.)
#include <windows.h>
#include <unknwn.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <new>

#include "Dll.h"
#include "FaceProvider.h"
#include "Guid.h"

static LONG g_cRef = 0;
HINSTANCE g_hinst = nullptr;

static const wchar_t* const kProviderName = L"FaceCp Face Login";

class CClassFactory : public IClassFactory
{
public:
    CClassFactory() : _cRef(1) {}

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv)
    {
        static const QITAB qit[] =
        {
            QITABENT(CClassFactory, IClassFactory),
            {0},
        };
        return QISearch(this, qit, riid, ppv);
    }

    IFACEMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&_cRef); }

    IFACEMETHODIMP_(ULONG) Release()
    {
        const LONG cRef = InterlockedDecrement(&_cRef);
        if (!cRef)
        {
            delete this;
        }
        return cRef;
    }

    IFACEMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv)
    {
        if (pUnkOuter)
        {
            *ppv = nullptr;
            return CLASS_E_NOAGGREGATION;
        }
        return FaceProvider_CreateInstance(riid, ppv);
    }

    IFACEMETHODIMP LockServer(BOOL bLock)
    {
        if (bLock)
        {
            DllAddRef();
        }
        else
        {
            DllRelease();
        }
        return S_OK;
    }

private:
    ~CClassFactory() {}
    LONG _cRef;
};

static HRESULT CClassFactory_CreateInstance(REFCLSID rclsid, REFIID riid, void** ppv)
{
    *ppv = nullptr;
    if (CLSID_FaceCp != rclsid)
    {
        return CLASS_E_CLASSNOTAVAILABLE;
    }

    auto* factory = new (std::nothrow) CClassFactory();
    if (!factory)
    {
        return E_OUTOFMEMORY;
    }
    const HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

void DllAddRef() { InterlockedIncrement(&g_cRef); }
void DllRelease() { InterlockedDecrement(&g_cRef); }

STDAPI DllCanUnloadNow()
{
    return (g_cRef > 0) ? S_FALSE : S_OK;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv)
{
    return CClassFactory_CreateInstance(rclsid, riid, ppv);
}

// ---- self-registration -------------------------------------------------------

static HRESULT SetKeyStringValue(HKEY root, PCWSTR subKey, PCWSTR valueName, PCWSTR data)
{
    HKEY hKey = nullptr;
    LONG status = RegCreateKeyExW(root, subKey, 0, nullptr, REG_OPTION_NON_VOLATILE,
                                  KEY_WRITE, nullptr, &hKey, nullptr);
    if (status != ERROR_SUCCESS)
    {
        return HRESULT_FROM_WIN32(status);
    }
    const DWORD cb = static_cast<DWORD>((lstrlenW(data) + 1) * sizeof(wchar_t));
    status = RegSetValueExW(hKey, valueName, 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(data), cb);
    RegCloseKey(hKey);
    return HRESULT_FROM_WIN32(status);
}

STDAPI DllRegisterServer()
{
    wchar_t clsid[64] = {};
    if (StringFromGUID2(CLSID_FaceCp, clsid, ARRAYSIZE(clsid)) == 0)
    {
        return E_FAIL;
    }

    wchar_t dllPath[MAX_PATH] = {};
    if (GetModuleFileNameW(g_hinst, dllPath, ARRAYSIZE(dllPath)) == 0)
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    wchar_t cpKey[300] = {};
    StringCchPrintfW(cpKey, ARRAYSIZE(cpKey),
                     L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\Credential Providers\\%s",
                     clsid);
    HRESULT hr = SetKeyStringValue(HKEY_LOCAL_MACHINE, cpKey, nullptr, kProviderName);

    if (SUCCEEDED(hr))
    {
        wchar_t clsidKey[160] = {};
        StringCchPrintfW(clsidKey, ARRAYSIZE(clsidKey), L"SOFTWARE\\Classes\\CLSID\\%s", clsid);
        hr = SetKeyStringValue(HKEY_LOCAL_MACHINE, clsidKey, nullptr, kProviderName);

        if (SUCCEEDED(hr))
        {
            wchar_t inprocKey[200] = {};
            StringCchPrintfW(inprocKey, ARRAYSIZE(inprocKey),
                             L"SOFTWARE\\Classes\\CLSID\\%s\\InprocServer32", clsid);
            hr = SetKeyStringValue(HKEY_LOCAL_MACHINE, inprocKey, nullptr, dllPath);
            if (SUCCEEDED(hr))
            {
                hr = SetKeyStringValue(HKEY_LOCAL_MACHINE, inprocKey, L"ThreadingModel", L"Apartment");
            }
        }
    }
    return hr;
}

STDAPI DllUnregisterServer()
{
    wchar_t clsid[64] = {};
    if (StringFromGUID2(CLSID_FaceCp, clsid, ARRAYSIZE(clsid)) == 0)
    {
        return E_FAIL;
    }

    wchar_t cpKey[300] = {};
    StringCchPrintfW(cpKey, ARRAYSIZE(cpKey),
                     L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\Credential Providers\\%s",
                     clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, cpKey);

    wchar_t clsidKey[160] = {};
    StringCchPrintfW(clsidKey, ARRAYSIZE(clsidKey), L"SOFTWARE\\Classes\\CLSID\\%s", clsid);
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, clsidKey);

    return S_OK;
}

STDAPI_(BOOL) DllMain(HINSTANCE hinstDll, DWORD dwReason, void*)
{
    if (dwReason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hinstDll);
    }
    g_hinst = hinstDll;
    return TRUE;
}
