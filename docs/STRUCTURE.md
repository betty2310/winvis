# Project Structure

How the `winvis.slnx` solution is organized into Visual Studio projects, and how each maps to the vocabulary in [CONTEXT.md](../CONTEXT.md). The two-component, two-language shape is decided in [ADR 0002](./adr/0002-two-component-two-language-split.md).

## Solution map

```
winvis.slnx
│
│  ── POC (walking skeleton) ─────────────────────────────
├── FaceCp/                  C++   COM DLL        Credential Provider   ← repurposed from FaceAuth
├── FaceAuthService/         C#    Windows Service (worker EXE)  Face Auth Service   [new]
├── tests/
│   ├── FaceAuthService.Tests/   C#   xUnit       service-module tests   [new]
│   └── FaceCp.Tests/            C++  GoogleTest  serializer + codec tests   [new]
│
│  ── Enrollment side (not in POC) ────────────────────────
├── VietnamCIDReader/        C#    EXE            Face Provider feeder (reads CCCD DG2)
│
│  ── Unused / out of scope ───────────────────────────────
├── SCardReader/             C++   Console EXE    no POC role (native PC/SC experiment)
│
│  ── Future ──────────────────────────────────────────────
└── FaceSyncService/         C#    Windows Service   Sync Service (service 3)   [later]
```

> The folders above are shown grouped for clarity; the repo is currently flat. Moving the test projects under `tests/` (and optionally the components under `src/`) is an optional tidy — do it when adopting this structure, not before.

## Projects

| Project | Lang | Output | Role (glossary term) | In POC |
|---|---|---|---|---|
| **FaceCp** | C++ | COM DLL | **Credential Provider** | ✅ |
| **FaceAuthService** | C# | Windows Service (worker EXE) | **Face Auth Service** | ✅ |
| **FaceAuthService.Tests** | C# | xUnit test EXE | — | ✅ |
| **FaceCp.Tests** | C++ | GoogleTest EXE | — | ✅ |
| **VietnamCIDReader** | C# | EXE | **Face Provider** (enrollment side) | ⛔ kept, not built on |
| **SCardReader** | C++ | Console EXE | none | ⛔ unused |
| **FaceSyncService** | C# | Windows Service | **Sync Service** | 🔜 later |

## Where each module lives

(★ = deep module — see the PRD's Modules section.)

**FaceCp** (C++ DLL)
- Provider class (`ICredentialProvider`) — tile per Usage Scenario
- Credential class (`ICredentialProviderCredential`) — button, async, error state
- Pipe Client — named-pipe transport to the service
- ★ Credential Serializer — `KERB_INTERACTIVE_UNLOCK_LOGON` packing
- ★ Pipe Protocol codec (C++ side)

**FaceAuthService** (C#)
- Pipe Server / Service Host — transport + orchestration
- Camera Capture — OpenCvSharp, persists the Live Capture to disk
- ★ Verdict — `Evaluate(frame) → MatchVerdict` (POC: random)
- ★ Credential Provisioner — config → hardcoded `{username, password}`
- ★ Pipe Protocol codec (C# side)

## IPC contract (canonical)

Implemented once per language (ADR 0002), kept in sync here. Named pipe `\\.\pipe\FaceAuth`, global namespace, ACL restricted to SYSTEM, length-prefixed JSON.

- **Request** → `{ scenario: "logon" | "unlock", targetUser?: string }`
- **Response** ← `{ ok: bool, username?: string, password?: string, reason?: string }`
  (`username`/`password` present only when `ok` is true; `reason` carries the UI error when false.)

## Adopting this structure (mechanical steps, not yet done)

1. Convert `FaceAuth` → `FaceCp`: `ConfigurationType` `Application` → `DynamicLibrary`, add COM exports (`DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`/`DllUnregisterServer`) and a `.def`, rename folder/project.
2. Add `FaceAuthService` (.NET worker service) and the two test projects to `winvis.slnx`.
3. Fix the existing solution path bug: `winvis.slnx` references `VietnamCIDReader/VietnamCIDReader/VietnamCIDReader.csproj`, but the project is at `VietnamCIDReader/VietnamCIDReader.csproj`.
4. Decide whether to keep or drop `SCardReader`.
