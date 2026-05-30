# PRD — Face Logon: POC Walking Skeleton

> Status: ready-for-agent · Scope: proof-of-concept · Vocabulary: see [CONTEXT.md](../CONTEXT.md) · Decisions: see [ADR 0001](./adr/0001-credential-strategy.md)

## Problem Statement

A user wants to sign in to Windows with their face instead of typing a password — from the **real Windows logon screen**, in every case: cold boot, after logout, and after sleep/lock. Today they type a password every time.

Before investing in real face recognition, the team needs to know whether the surrounding machinery is even feasible: a **custom Credential Provider** that actually logs Windows in, a privileged service that can reach the webcam from the **secure desktop** where nobody is logged in yet, and cross-session communication between them. The recognition algorithm is the *least* uncertain part; the plumbing is the risk. This POC exists to retire that risk.

## Solution

A custom **Credential Provider (CP)** adds a "Login with Face" tile to the Windows logon and unlock screens. Pressing the button asks the always-on **Face Auth Service** to take a **Live Capture** from the webcam and return a **Match Verdict**. In this POC the service captures a *real* frame (and saves it to disk so success is visible) but, instead of matching, returns a **random** pass/fail so both outcomes are observable on repeated attempts. On pass, the CP serializes a pre-configured local-admin credential and Windows logs the user in; on fail, the tile shows an error and stays on the lock screen.

The result is a **walking skeleton** that exercises every piece of the real architecture — tile, button, async UI, camera capture at the secure desktop, cross-session IPC, and actual Windows logon — with the matching algorithm isolated behind a single swappable seam.

## User Stories

**Signing in (End User)**

1. As an end user, I want a "Login with Face" tile on the Windows logon screen, so that I can sign in without typing my password.
2. As an end user, I want the face tile on the unlock screen after I lock my PC, so that I unlock the same way I log in.
3. As an end user, I want the face tile after resuming from sleep, so that face sign-in works every time the lock screen appears.
4. As an end user, I want the face tile after logging out, so that the next login can use my face.
5. As an end user, I want a clear button to start face sign-in, so that I control when the camera activates.
6. As an end user, I want a "Checking…" state while it works, so that I know it didn't freeze.
7. As an end user, I want the logon screen to stay responsive while the camera runs, so that the UI never appears hung.
8. As an end user, I want to land straight on my desktop when recognition passes, so that sign-in is effortless.
9. As an end user, I want a clear on-screen error when recognition fails, so that I know to retry or use another method.
10. As an end user, when face sign-in fails I want to stay on the lock screen and be able to retry, so that a failure never locks me out.
11. As an end user, I want to be logged into the correct pre-configured account, so that I get my own session.
12. As an end user, I want face sign-in on a cold boot, so that I can use it as my primary login.
13. As an end user, I want unlock to only ever return me to my own locked session, so that face-unlock can't drop me into someone else's account.

**Installing & operating (Operator / Developer)**

14. As an operator, I want the Face Auth Service to start automatically at boot before the logon screen, so that face sign-in is available at the very first login.
15. As an operator, I want the service to run as LocalSystem, so that it has the privilege to reach the camera and respond at the secure desktop.
16. As an operator, I want the hardcoded test username and password in a config file read by the service, so that I can point the POC at my local-admin account without recompiling.
17. As an operator, I want the Live Capture saved to a fixed location under ProgramData, so that I can open the image and confirm the camera actually captured a face.
18. As an operator, I want the service to log each request and outcome, so that I can diagnose the IPC and capture steps.
19. As an operator, I want a single documented step to register the CP and install the service, so that I can deploy to a test laptop.
20. As an operator, I want to verify camera capture both while logged in and at the logon screen, so that I learn early whether session-0 capture is feasible on this hardware.
21. As an operator, I want the named pipe restricted to SYSTEM, so that a normal user process can't forge a Match Verdict.

**Building for the future (Developer)**

22. As a developer, I want real camera capture to replace any artificial delay, so that the "Checking…" pause reflects real work.
23. As a developer, I want the verdict to be random in the POC, so that I observe both the login and error paths without changing config.
24. As a developer, I want the matching logic isolated behind a single Verdict seam, so that real recognition can replace the random stub later without touching the CP, IPC, or service plumbing.
25. As a developer, I want the CP and service to talk over a neutral named-pipe protocol, so that the C++ provider and C# service interoperate regardless of language.
26. As a developer, I want the credential-serialization code isolated, so that the finicky `KERB_INTERACTIVE_UNLOCK_LOGON` packing can be tested with known inputs.
27. As a developer, I want the IPC message contract defined once, so that both ends agree on request/response shapes.
28. As a developer, I want the service to survive sleep/resume, so that it's ready to capture immediately on wake.
29. As a developer, I want to prove the skeleton end-to-end (tile → button → capture → verdict → login/error), so that I know the architecture is sound before building real recognition.

## Implementation Decisions

**Two components, two languages.** The **Credential Provider** is a C++ in-proc COM server loaded into `LogonUI.exe`; the **Face Auth Service** is a C#/.NET LocalSystem Windows Service. (Recorded in [ADR 0002](./adr/0002-two-component-two-language-split.md): a CP must be native COM; the service is C# so it can later host OpenCV and SQLite. The concrete project layout is in [STRUCTURE.md](./STRUCTURE.md).)

**The CP stays thin.** It owns no camera and no secrets.
- The **Provider class** (`ICredentialProvider`) accepts `CPUS_LOGON` and `CPUS_UNLOCK_WORKSTATION` Usage Scenarios and enumerates a single face tile; it rejects other scenarios.
- The **Credential class** (`ICredentialProviderCredential`) owns the button (a command link), the "Checking…"/error field state, the async trigger, and serialization.

**Async, never blocking.** The button click fires the IPC request on a background thread and returns immediately, setting the tile to "Checking…". When the Match Verdict arrives, the provider raises `CredentialsChanged`; on re-query, `GetSerialization` returns the credential with auto-logon. The UI thread is never blocked on the ~1–2s capture.

**Credential strategy — password replay (ADR 0001).** The Face Auth Service holds a single hardcoded local-admin user's username + password in its config and returns them on a pass. The CP packs them into a `KERB_INTERACTIVE_UNLOCK_LOGON` buffer. No secrets live in the CP.

**Camera capture lives in the service.** Capture uses OpenCvSharp (`VideoCapture(0)`), and the captured frame is written to a fixed path under `C:\ProgramData\FaceAuth\` so capture success is inspectable. This deliberately puts capture in a session-0 LocalSystem service — the feasibility question this POC answers.

**The Verdict seam.** Matching is isolated behind one interface, `Evaluate(frame) → MatchVerdict`. The POC implementation ignores the frame and returns a random pass/fail. Real recognition slots in here later with no change to its callers.

**IPC contract.** A named pipe in the global namespace (`\\.\pipe\FaceAuth`), service = server, CP = client, both running as SYSTEM, ACL restricted to SYSTEM. The wire format is length-prefixed JSON (neutral, since the two ends are different languages). The message shapes:
- Request: a Usage Scenario tag and (for unlock) the target user.
- Response: `ok` (bool), and on success `username` + `password`; on failure a `reason` string for the UI.

**Service lifecycle.** Installed as auto-start (not delayed) so it is running before the logon screen; runs as LocalSystem; stays resident across sleep/resume.

**Future seam (not built now).** The real Reference Faces will live in a **Local Reference Store** (SQLite) as rows shaped roughly `{ user, embedding[], model_version }`, written by the **Sync Service** pulling from the **Face Provider** server. The POC neither creates the store nor the sync; it only keeps the Verdict seam shaped so they can be added behind it.

### Modules

Deep modules (simple interface, hidden complexity, swappable/testable in isolation) are marked ★.

*Service (C#):*
- ★ **Verdict** — `Evaluate(frame) → MatchVerdict`. POC: random. The auth core seam.
- ★ **Pipe Protocol (codec)** — encode/decode request & response messages to/from the length-prefixed JSON wire format. Pure, no transport.
- ★ **Credential Provisioner** — reads the config and yields the hardcoded `{username, password}` on a pass.
- **Camera Capture** — `Capture() → frame`, wraps OpenCvSharp, persists the frame to disk. (Integration-only; binds a real device.)
- **Pipe Server / Service Host** — named-pipe transport + orchestration (capture → verdict → provision → respond). Glue.

*Credential Provider (C++):*
- ★ **Credential Serializer** — `Serialize(username, password) → CredBuffer` producing the `KERB_INTERACTIVE_UNLOCK_LOGON`.
- ★ **Pipe Protocol (codec)** — the C++ mirror of the same message contract.
- **Pipe Client** — named-pipe transport to the service. Glue.
- **Provider class / Credential class** — COM surface and the async/auto-logon coordination. Framework-bound glue.

### Project Structure

One project per component in `winvis.slnx`; full map in [STRUCTURE.md](./STRUCTURE.md). The POC projects:

| Project | Lang | Output | Holds |
|---|---|---|---|
| **FaceCp** | C++ | COM DLL | Provider/Credential classes, Pipe Client, ★Credential Serializer, ★Pipe Protocol |
| **FaceAuthService** | C# | Windows Service (worker EXE) | Pipe Server/Host, Camera Capture, ★Verdict, ★Credential Provisioner, ★Pipe Protocol |
| **FaceAuthService.Tests** | C# | xUnit | service-module tests |
| **FaceCp.Tests** | C++ | GoogleTest | serializer + codec tests |

`FaceCp` is the existing `FaceAuth` project converted from a console EXE to a COM DLL. `SCardReader` and `VietnamCIDReader` are not part of the POC (the latter is the enrollment-side Face Provider feeder). The Sync Service ships later as a `FaceSyncService` project.

## Testing Decisions

A good test asserts **external behavior**, not implementation details: given an input, the observable output is correct. Tests target the deep modules whose contracts must stay stable as the real matcher and store are added later.

**To be tested (unit, in isolation):**
- **Pipe Protocol codec** (both C# and C++) — round-trip: a request/response object encodes and decodes back to an equal value; malformed/short buffers are rejected. This locks the cross-language contract.
- **Verdict seam** — the POC implementation returns a well-formed Match Verdict and can produce both outcomes; the interface is what the future real matcher must satisfy.
- **Credential Serializer (C++)** — given a known username/password, the produced buffer decodes to the expected `KERB_INTERACTIVE_UNLOCK_LOGON` fields. This is finicky and security-critical, so it earns known-vector tests.
- **Credential Provisioner** — given a test config, returns the expected credential; missing/garbled config fails cleanly.

**Not unit-tested (integration / manual smoke):**
- **Camera Capture** — verified by running the service and eyeballing the saved frame, logged-in first then at the logon screen.
- **Pipe transport, Provider/Credential COM classes, end-to-end logon** — verified by the demo: tile appears → button → "Checking…" → login or error.

**Prior art:** none — the repo (`VietnamCIDReader`, `FaceAuth`, `SCardReader`) has no test suite yet. This PRD establishes the first one: a C# xUnit project for the service-side modules, and a small native test target (GoogleTest or the VS C++ test framework) for the Credential Serializer and C++ codec.

## Out of Scope

- Real face matching / embeddings (the Verdict seam stays random).
- The **Local Reference Store** (SQLite) and any persistence of faces.
- The **Sync Service** (service 3) and the **Face Provider** server API.
- Liveness / anti-spoofing — explicitly deferred, and noted in ADR 0001 as a must-do before this is ever more than a POC.
- Multiple users, 1:N "the face picks the user", Active Directory / domain accounts, enrollment flows.
- Production credential security (DPAPI-at-rest, passwordless Hello/NGC, smartcard/cert logon).
- Reading the CCCD at the laptop / at logon — `VietnamCIDReader` is enrollment-side only.

## Further Notes

- **Top feasibility risk:** camera capture from a LocalSystem **session-0** service at the **secure desktop**. It works on many machines via Media Foundation but can be blocked by camera-privacy policy or fail on some integrated cameras; Windows Hello itself uses dedicated biometric sensors there, not a generic webcam. The POC tests this in two stages (logged-in, then at logon). If it fails, the architecture needs a rethink — better learned now.
- **Build order (risk-first):** (1) CP tile that logs in with the hardcoded credential — no camera, no IPC; (2) standalone service that captures and saves a frame, tested logged-in then session-0; (3) glue with the named pipe + random verdict + async auto-logon. Steps 1 and 2 are independent.
- **Pending ADR 0003:** "capture in the LocalSystem service via Media Foundation/OpenCV, accepting the session-0 risk" — to be written only after step 2 proves it works on the target hardware, so it records reality.
- **Observability is a feature here:** the saved `last_capture.jpg` and service logs are how a human confirms each invisible step actually happened.
