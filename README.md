# winvis — Face Logon (POC walking skeleton)

Sign in to Windows with your face from the **real logon/unlock screen**. This
repository is a proof-of-concept that proves the *plumbing* — a custom Credential
Provider that actually logs Windows in, a privileged service that can reach the
webcam from the secure desktop, and cross-session IPC between them. The face
**matching** itself is deliberately stubbed (random pass/fail) behind one
swappable seam; everything around it is real.

> New here? Read this file, then the domain glossary in
> [CONTEXT.md](CONTEXT.md) and the spec in [docs/PRD.md](docs/PRD.md). To run it,
> see [docs/INSTALL.md](docs/INSTALL.md).

---

## What happens when you sign in

```
   SECURE DESKTOP  (LogonUI session)                SESSION 0  (LocalSystem)
 ┌───────────────────────────────────┐           ┌────────────────────────────────┐
 │ FaceCp.dll   (C++ in-proc COM)     │           │ FaceAuthService   (C# service)  │
 │                                    │           │                                 │
 │  Provider  ── enumerates ──▶ tile  │           │  Pipe server (ACL: SYSTEM only) │
 │  Credential                        │  named    │      │                          │
 │   click "Login with Face"          │  pipe     │      ▼                          │
 │     └─▶ Pipe Client ───────────────┼──────────▶│   RequestHandler                │
 │                                    │  request  │      ├─▶ Camera Capture (OpenCV) │
 │                                    │           │      │     saves last_capture.jpg│
 │                                    │  response │      ├─▶ Verdict  (random ★)     │
 │   verdict {ok, user, pass} ◀───────┼───────────┤      └─▶ Credential Provisioner │
 │     └─▶ Credential Serializer      │  (JSON)   │            (config → user,pass) │
 │           → KERB_INTERACTIVE_      │           │                                 │
 │             UNLOCK_LOGON blob      │           └────────────────────────────────┘
 │     └─▶ LogonUI → LSA → signed in  │
 └───────────────────────────────────┘
```

1. `LogonUI.exe` loads **FaceCp.dll** and asks it for tiles → the **Provider**
   shows one **"Login with Face"** tile.
2. The user clicks the command link → the **Credential** fires a request on a
   **background thread** (the tile shows "Checking…", the UI never blocks).
3. The **Pipe Client** sends `{scenario}` to `\\.\pipe\FaceAuth`; the service
   **captures** a frame, asks the **Verdict** (random), and on a pass
   **provisions** the configured credential.
4. The reply `{ok, username, password}` comes back; the Credential raises
   `CredentialsChanged`, and on re-query the **Credential Serializer** packs a
   `KERB_INTERACTIVE_UNLOCK_LOGON` that LSA accepts → **Windows logs in**.

The two halves are different languages and processes, so they speak a neutral
**length-prefixed-JSON** protocol over the pipe (see
[ADR 0002](docs/adr/0002-two-component-two-language-split.md)).

---

## Repository layout

| Path | Lang | Output | Role |
|---|---|---|---|
| [`FaceCp/`](FaceCp/README.md) | C++ | COM DLL | **Credential Provider** — the logon tile |
| [`FaceAuthService/`](FaceAuthService/README.md) | C# | Windows Service (exe) | **Face Auth Service** — camera, verdict, credential |
| [`tests/FaceCp.Tests/`](tests/FaceCp.Tests/README.md) | C++ | GoogleTest exe | native unit tests (serializer, codec) |
| [`tests/FaceAuthService.Tests/`](tests/FaceAuthService.Tests/README.md) | C# | xUnit | service-module unit tests |
| `VietnamCIDReader/` | C# | exe | CCCD reader — **enrollment side, not in the POC** ([README](VietnamCIDReader/README.md)) |
| `SCardReader/` | C++ | console | PC/SC experiment — **unused** ([README](SCardReader/README.md)) |
| `docs/` | — | — | [PRD](docs/PRD.md), [STRUCTURE](docs/STRUCTURE.md), [INSTALL](docs/INSTALL.md), [ADRs](docs/adr/) |
| `tools/` | — | — | `build.cmd`, `run-cpp-tests.cmd`, `nuget.exe` (the C++ build/test helpers) |

`winvis.slnx` ties the projects together. `packages/` (NuGet, git-ignored) is
restored on demand.

---

## The seams (where to plug in real work)

These deep modules have a small interface and hidden complexity, and are
**unit-tested** so they stay stable as the real product grows:

| Seam | Lives in | Today | Replace with |
|---|---|---|---|
| ★ **Verdict** | `FaceAuthService/Matching/Verdict.cs` (`IVerdict.Evaluate`) | random pass/fail | real face recognition |
| ★ **Pipe Protocol codec** | `FaceCp/PipeProtocol.*` + `FaceAuthService/Ipc/PipeProtocol.cs` | JSON over pipe | the wire contract (change both) |
| ★ **Credential Serializer** | `FaceCp/CredentialSerializer.*` | KERB password replay | (stays — it's the Windows contract) |
| ★ **Credential Provisioner** | `FaceAuthService/Credentials/CredentialProvisioner.cs` | hardcoded config | a real secret store |

**To add real face matching** you only touch the Verdict seam — implement
`IVerdict`, register it in [`FaceAuthService/Program.cs`](FaceAuthService/Program.cs)
in place of `RandomVerdict`. The CP, IPC, and the rest of the service are
untouched. See each project README for details.

---

## Prerequisites

- **Visual Studio 18** (Insiders) with the **C++ desktop** workload — toolset
  **v145** (MSVC 14.5x). The native helpers assume it at
  `C:\Program Files\Microsoft Visual Studio\18\Insiders`.
- **.NET SDK 10**.
- Windows 11 x64. A webcam (for the camera step).

## Build

```powershell
# C++ credential provider (Debug or Release)
tools\build.cmd FaceCp\FaceCp.vcxproj Release

# C# service
dotnet build FaceAuthService\FaceAuthService.csproj -c Release
```

`tools\build.cmd` wraps `vcvars64` + MSBuild so you don't need a Developer
prompt. A *whole-solution* build needs Visual Studio (it mixes `.vcxproj` and
`.csproj`); the dotnet CLI alone won't compile the native projects.

## Test

```powershell
tools\run-cpp-tests.cmd tests\FaceCp.Tests\FaceCp.Tests.vcxproj   # 17 GoogleTest
dotnet test tests\FaceAuthService.Tests                            # 21 xUnit
```

**Testing philosophy** (TDD, see the per-project READMEs): the pure deep modules
above are unit-tested through their public interfaces. The COM tile, the camera,
the pipe transport, and the actual logon are **integration / manual** — verified
by the demo in [docs/INSTALL.md](docs/INSTALL.md), not by unit tests, because
they need a real device and a real secure-desktop logon.

## Run / install

See [docs/INSTALL.md](docs/INSTALL.md): publish + `sc create` the service,
`regsvr32` the CP, then lock the screen and click the tile. **Test on a VM or a
spare machine** — a credential provider runs on the secure desktop.

---

## Adding a feature — where to start

| You want to… | Touch | Notes |
|---|---|---|
| Add real face recognition | `IVerdict` impl + register in `Program.cs` | the one intended extension point |
| Persist reference faces | new module behind the Verdict seam | the future Local Reference Store (SQLite) |
| Change the tile (fields, text, image) | `FaceCp/Fields.h` + `FaceCredential.*` | see FaceCp README |
| Change the request/response shape | **both** codecs + [STRUCTURE.md](docs/STRUCTURE.md) IPC section | keep the two languages in sync |
| Pass the unlocking user to the service | `Request.targetUser` (already in the contract) | CP fills it on unlock; service can use it |

Conventions: use the vocabulary in [CONTEXT.md](CONTEXT.md) for names; record
cross-cutting decisions as ADRs in [docs/adr/](docs/adr/); keep the deep modules
free of framework/transport dependencies so they stay testable.

## Further reading

- [CONTEXT.md](CONTEXT.md) — domain glossary (use these words)
- [docs/PRD.md](docs/PRD.md) — the POC spec and build order
- [docs/STRUCTURE.md](docs/STRUCTURE.md) — project map + the canonical IPC contract
- [docs/INSTALL.md](docs/INSTALL.md) — install + manual smoke test
- [docs/adr/](docs/adr/) — 0001 credential strategy, 0002 two-component split
