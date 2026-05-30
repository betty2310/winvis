# FaceAuthService — the Face Auth Service

The always-on **C# LocalSystem Windows Service**. It owns the camera, takes a
Live Capture from the secure desktop, returns a Match Verdict, and on a pass
replays a configured credential to the [Credential Provider](../FaceCp/README.md)
over `\\.\pipe\FaceAuth`.

All the "real work" lives here (not in the CP) so it can be written in C# with
good tooling and later host OpenCV + SQLite (see
[ADR 0002](../docs/adr/0002-two-component-two-language-split.md)). Target:
`net10.0-windows`.

## Layout

| File | Role |
|---|---|
| `Program.cs` | host + DI wiring; `AddWindowsService`; binds config |
| `Ipc/PipeProtocol.cs` | ★ the codec — `Request`/`Response` ⇄ length-prefixed JSON (mirror of the C++ codec) |
| `Matching/Verdict.cs` | ★ the **Verdict seam**: `IVerdict.Evaluate(Frame) → MatchVerdict`, plus the POC `RandomVerdict` |
| `Credentials/CredentialProvisioner.cs` | ★ config → `Credential` on a pass; fails cleanly when unconfigured (`FaceAuthOptions`) |
| `Service/RequestHandler.cs` | the orchestration core: capture → verdict → provision → respond (+ `ICameraCapture`) |
| `Service/CameraCapture.cs` | OpenCvSharp `VideoCapture(0)`; saves `C:\ProgramData\FaceAuth\last_capture.jpg` |
| `Service/FaceAuthPipeServer.cs` | the named-pipe transport (SYSTEM-only ACL), one request/response per connection |

★ = deep module, **unit-tested** — see
[tests](../tests/FaceAuthService.Tests/README.md). The camera and the pipe
transport are integration glue (manual/smoke).

## How a request flows through the code

`FaceAuthPipeServer` accepts a connection → reads a framed `Request` →
`PipeProtocol.DecodeRequest` → `RequestHandler.Handle`:

```
camera.Capture()                 -> Frame (also saved to disk)
verdict.Evaluate(frame)          -> IsMatch?
  └─ no  -> Response(ok:false, reason:"Face not recognized.")
  └─ yes -> provisioner.Provision()
              └─ null -> Response(ok:false, reason:"No credential configured.")
              └─ cred -> Response(ok:true, username, password)
```

→ `PipeProtocol.EncodeResponse` → written back framed. Every request and outcome
is logged.

## Configure

`appsettings.json` (or the copy next to the published exe):

```json
"FaceAuth": { "Username": ".\\YourLocalUser", "Password": "YourPassword" }
```

`.\Name` = a local account. **POC only** — a stored plaintext password is a
deliberate simplification ([ADR 0001](../docs/adr/0001-credential-strategy.md)),
not production-safe.

## Build & run

```powershell
dotnet build FaceAuthService\FaceAuthService.csproj -c Release
dotnet run   --project FaceAuthService          # run as a console app while logged in
# install as an auto-start LocalSystem service: see docs/INSTALL.md (sc create ...)
```

NuGet: `OpenCvSharp4` + `OpenCvSharp4.runtime.win` (camera),
`Microsoft.Extensions.Hosting.WindowsServices` (service host). The OpenCvSharp
native DLL ships with `dotnet publish`.

## Extend — plug in real face recognition

This is the headline extension point. The matcher is isolated behind **one
interface**:

```csharp
public interface IVerdict { MatchVerdict Evaluate(Frame frame); }
```

1. Implement it (e.g. `class FaceMatcher : IVerdict` using your model + a
   reference store), reading the image bytes from `frame.Data`.
2. Register it in `Program.cs`, replacing the POC line:
   ```csharp
   builder.Services.AddSingleton<IVerdict, FaceMatcher>();   // was RandomVerdict
   ```

Nothing else changes — the CP, the pipe, `RequestHandler`, and the provisioner
are untouched. The future **Local Reference Store** (SQLite) and **Sync Service**
slot in behind this same seam (PRD §Further seam).

Other extensions: change the wire contract → edit this codec **and** the C++
mirror (`FaceCp/PipeProtocol.*`) + [STRUCTURE.md](../docs/STRUCTURE.md); use the
unlock `targetUser` (already decoded into `Request`) to scope the match.

## Gotchas

- **Session-0 camera is the top feasibility risk** — capture works logged-in but
  can be blocked at the secure desktop on some hardware. Verify in two stages
  (logged-in, then at the lock screen) and check `last_capture.jpg`.
- The pipe ACL is **SYSTEM-only**, so you can't connect from a normal user
  process to test it — the CP runs as SYSTEM inside LogonUI, which can. The
  framing + orchestration are unit-tested instead.
- Keep the deep modules (`Ipc`, `Matching`, `Credentials`) free of OpenCvSharp /
  hosting dependencies so they stay fast to unit-test; only `Service/` binds the
  device and transport.

## See also

- [tests/FaceAuthService.Tests](../tests/FaceAuthService.Tests/README.md)
- [Solution README](../README.md) · [INSTALL](../docs/INSTALL.md) ·
  [STRUCTURE](../docs/STRUCTURE.md) (canonical IPC contract)
