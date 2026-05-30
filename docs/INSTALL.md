# Installing the Face Logon walking skeleton (POC)

Two components (ADR 0002):

- **FaceCp** — the C++ credential-provider DLL that puts a "Login with Face" tile
  on the Windows logon/unlock screen.
- **FaceAuthService** — the C# LocalSystem Windows Service that owns the camera,
  takes a Live Capture, returns a random Match Verdict, and on a pass replays a
  configured credential to the CP over `\\.\pipe\FaceAuth`.

On a click the CP asks the service for a verdict on a background thread (the tile
shows **Checking…**). If the service isn't running the CP **falls back** to a
local config so the tile still works for CP-only testing.

> ⚠️ A credential provider loads into `LogonUI.exe` on the secure desktop. **Test
> on a VM or a spare machine you can recover.** FaceCp only *adds* a tile, so
> password sign-in stays available — but keep a second admin account or Safe Mode
> handy the first time.

## 1. Build

```
tools\build.cmd FaceCp\FaceCp.vcxproj Release           :: -> FaceCp\x64\Release\FaceCp.dll
dotnet publish FaceAuthService -c Release -o C:\FaceAuth :: -> C:\FaceAuth\FaceAuthService.exe (+ OpenCvSharp native)
```

## 2. Install the Face Auth Service (auto-start, LocalSystem)

Edit `C:\FaceAuth\appsettings.json` and set the account the service replays on a
pass (use `.\Name` for a local account):

```json
"FaceAuth": { "Username": ".\\YourLocalUser", "Password": "YourPassword" }
```

Then (elevated):

```
sc create FaceAuthService binPath= "C:\FaceAuth\FaceAuthService.exe" start= auto obj= LocalSystem
sc start  FaceAuthService
```

`obj= LocalSystem` gives it the privilege to reach the camera and answer at the
secure desktop; `start= auto` makes it available before the first logon. (Note
the required space after each `=`.)

## 3. Register the CP

```
regsvr32 "C:\...\winvis\FaceCp\x64\Release\FaceCp.dll"
```

Writes, under HKLM, the Credential Providers entry + the CLSID InprocServer32
(CLSID `{2FEB2E60-102A-422D-8C47-484435E6D9A4}`, ThreadingModel Apartment).

Optional CP-only fallback (used only when the service is unreachable): copy
[`FaceCp\config.example.ini`](../FaceCp/config.example.ini) to
`C:\ProgramData\FaceAuth\config.ini`.

## 4. Camera feasibility (the top risk — test in two stages)

1. **Logged in:** with the service running, ask it for a verdict (lock then click
   the tile, or just confirm the file appears) and open
   `C:\ProgramData\FaceAuth\last_capture.jpg` — a real frame means capture works.
2. **At the logon screen (session 0):** repeat from the lock screen. If the frame
   is captured there too, session-0 capture is feasible on this hardware; if not,
   the architecture needs a rethink (better learned now — see PRD §Further Notes).

## 5. End-to-end smoke test (manual — cannot be verified headless)

1. Sign out or **Win+L**. On the logon/unlock screen open **Sign-in options** and
   pick the face tile.
2. Click **Login with Face**. The status shows **Checking…** while the service
   captures and decides.
3. **Pass:** Windows logs you into the configured account, and
   `last_capture.jpg` is updated.
4. **Fail:** you stay on the screen with a reason ("Face not recognized."); click
   again to retry. (The verdict is random, so repeated attempts show both paths.)

Confirm both **logon** (after sign-out/reboot) and **unlock** (after Win+L).

## 6. Diagnostics

- Service logs: `sc query FaceAuthService`; the service writes to the Windows
  event log / console (run `C:\FaceAuth\FaceAuthService.exe` in a console while
  logged in to watch request/verdict lines live).
- Saved capture: `C:\ProgramData\FaceAuth\last_capture.jpg`.
- Pipe ACL is SYSTEM-only, so a non-SYSTEM client cannot connect (by design).

## 7. Uninstall

```
regsvr32 /u "C:\...\winvis\FaceCp\x64\Release\FaceCp.dll"
sc stop   FaceAuthService
sc delete FaceAuthService
```

## What is and isn't real here

- **Real:** the tile, the async UI, camera capture at session 0, the named-pipe
  IPC, and an actual Windows logon.
- **Stubbed (the one swappable seam):** the Verdict is **random**, not face
  matching. Real recognition slots in behind `IVerdict.Evaluate` with no change to
  the CP, IPC, or service plumbing.
- The stored password is a deliberate POC simplification (ADR 0001), **not
  production-safe**, and there is **no liveness** — a photo would pass.
