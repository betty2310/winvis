# FaceCp — the Credential Provider

The C++ **in-proc COM DLL** that `LogonUI.exe` loads onto the secure logon
desktop. It renders the **"Login with Face"** tile, asks the
[Face Auth Service](../FaceAuthService/README.md) for a Match Verdict over the
named pipe, and on a pass serializes a credential that Windows logs in with.

It is deliberately **thin**: it owns no camera and no secrets. (A C++ COM DLL is
required here — C# in `LogonUI` is unsupported; see
[ADR 0002](../docs/adr/0002-two-component-two-language-split.md).)

CLSID: `{2FEB2E60-102A-422D-8C47-484435E6D9A4}`.

## Layout

**COM surface (framework glue)**
| File | Role |
|---|---|
| `Dll.cpp` / `Dll.h` | DLL exports (`DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`/`Unregister`), class factory, **self-registration** (writes the registry keys), ref counts |
| `FaceCp.def` | the exported entry points |
| `Guid.h` / `Guid.cpp` | the provider CLSID (allocated once in `Guid.cpp`) |
| `Fields.h` | the tile's fields: label, command-link button, status line |
| `CpHelpers.h` / `.cpp` | LSA auth-package lookup + field-descriptor copies (adapted from the MS sample) |

**Provider / Credential (the COM classes)**
| File | Role |
|---|---|
| `FaceProvider.h` / `.cpp` | `ICredentialProvider` — accepts `CPUS_LOGON`/`CPUS_UNLOCK_WORKSTATION`, enumerates one tile, raises `CredentialsChanged` for auto-logon |
| `FaceCredential.h` / `.cpp` | `ICredentialProviderCredential` — the button, the **async** trigger, the "Checking…"/error status, and `GetSerialization` |

**Deep modules (★ unit-tested in isolation — see [tests](../tests/FaceCp.Tests/README.md))**
| File | Role |
|---|---|
| `CredentialSerializer.h` / `.cpp` | `Serialize(user, pass, scenario) → bytes`: packs a `KERB_INTERACTIVE_UNLOCK_LOGON` with self-relative `UNICODE_STRING` offsets |
| `PipeProtocol.h` / `.cpp` | the C++ codec — encode/decode Request/Response to length-prefixed JSON (mirror of the C# codec) |

**Transport / config (glue)**
| File | Role |
|---|---|
| `PipeClient.h` / `.cpp` | connects to `\\.\pipe\FaceAuth`, sends the request, returns the response |
| `CredentialConfig.h` / `.cpp` + `config.example.ini` | local credential **fallback** used only when the service is unreachable |

## How a logon flows through the code

1. `CFaceProvider::SetUsageScenario` (LOGON/UNLOCK) → `CreateCredentialIfNeeded`
   makes one `CFaceCredential`.
2. User clicks the tile's command link → `CFaceCredential::CommandLinkClicked`
   sets "Checking…" and starts a worker thread (`RunVerdict`) — **returns
   immediately**, so LogonUI never hangs on the ~1–2 s capture.
3. `RunVerdict` calls `facecp::RequestVerdict` (the Pipe Client). On `ok` it
   stores `{username, password}`; on transport failure it falls back to
   `config.ini`; then it calls `CFaceProvider::RequestAutoLogon`.
4. `RequestAutoLogon` → `ICredentialProviderEvents::CredentialsChanged`. LogonUI
   re-queries: `GetCredentialCount` returns `pbAutoLogonWithDefault = TRUE`.
5. LogonUI calls `CFaceCredential::GetSerialization` → `facecp::Serialize` →
   `CPGSR_RETURN_CREDENTIAL_FINISHED`. LSA logs the user in.

## Build & register

```powershell
tools\build.cmd FaceCp\FaceCp.vcxproj Release        # -> FaceCp\x64\Release\FaceCp.dll
regsvr32 "C:\...\winvis\FaceCp\x64\Release\FaceCp.dll"   # elevated; /u to remove
```

Toolset **v145**, C++20, Unicode, x64 (LogonUI is 64-bit). NuGet:
`nlohmann.json` (header-only JSON, restored to `packages/`). Links `Secur32`,
`Shlwapi`, `Ole32`, `Advapi32`.

## Extend

- **New tile field** (e.g. an image, a checkbox): add an id to `Fields.h`, the
  descriptor + state pair, then handle it in the `CFaceCredential::Get*`/`Set*`
  methods.
- **Change the wire contract**: edit `PipeProtocol.*` **and** the C# mirror in
  `FaceAuthService/Ipc/PipeProtocol.cs`, plus the IPC section of
  [STRUCTURE.md](../docs/STRUCTURE.md). The codec is round-trip-tested on both
  sides — add a test first.
- **Fill `targetUser` on unlock**: set `request.targetUser` in `RunVerdict` so
  the service can scope the match to the locked user.

## Gotchas

- It runs in `LogonUI.exe` on the **secure desktop** — you can't casually attach
  a debugger. Add logging or test on a **VM** you can recover.
- FaceCp only *adds* a tile; the password provider still works, so a bug doesn't
  lock you out — but be careful.
- All strings are wide (`std::wstring`/UTF-16). The serializer is
  security-critical and **finicky** (self-relative offsets) — it earns the
  known-vector tests; change it test-first.
- `GetSerialization`'s buffer is `CoTaskMemAlloc`'d (LogonUI frees it); the
  serializer returns a `std::vector` that the COM layer copies in.

## See also

- [tests/FaceCp.Tests](../tests/FaceCp.Tests/README.md) — the native unit tests
- [Solution README](../README.md) · [INSTALL](../docs/INSTALL.md) ·
  [ADR 0001](../docs/adr/0001-credential-strategy.md) (why password replay)
- Reference: Microsoft `samplecredentialprovider`
  (WindowsSDK7-Samples) — the COM patterns are adapted from it.
