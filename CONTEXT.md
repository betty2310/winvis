# winvis

Face-based Windows logon: a custom credential provider on the Windows logon screen that authenticates a user by matching a live camera frame against an enrolled reference face.

## Language

### Logon surface

**Credential Provider (CP)**:
The COM DLL that `LogonUI.exe` loads onto the secure logon desktop to present sign-in options. Ours renders the face-login tile.
_Avoid_: logon service, login plugin, logon app.

**Provider class**:
The `ICredentialProvider` implementation (`CSampleProvider` in the Microsoft sample). Decides *which* tiles appear for a given Usage Scenario. Holds no per-tile UI logic.

**Credential class**:
The `ICredentialProviderCredential` implementation (`CSampleCredential`). One per tile; owns the button, the field state, and serialization (`GetSerialization`). The user actually interacts with this, not the Provider class.

**Usage Scenario**:
The context `LogonUI` is in when it loads the CP, passed to the Provider class as a `CPUS_*` value — e.g. logon, unlock. Determines which tiles we show.

### Faces

**Live Capture**:
The camera frame taken at sign-in time, to be compared against a Reference Face.
_Avoid_: screenshot, photo, snapshot.

**Reference Face**:
The enrolled face data for a user that a Live Capture is compared against. (Open: stored as an image vs a numeric template/embedding — to be decided.)
_Avoid_: enrolled photo.

**Face Provider**:
The remote server whose API serves enrolled faces; the Sync Service pulls Reference Faces from it. (Open: how faces get *into* the server — likely `VietnamCIDReader` reading a CCCD DG2 portrait on the enrollment side.)
_Avoid_: face provider app, my server, the backend.

**Match Verdict**:
The result the Face Auth Service returns for a Live Capture: whether it matches, and which user.

### Services

**Face Auth Service** (service 2):
The always-on Windows Service (LocalSystem) that owns the camera, takes the Live Capture, and matches it against the Local Reference Store. Answers the CP over IPC. The CP does none of this.
_Avoid_: auth service.

**Sync Service** (service 3):
A background Windows Service that polls the Face Provider API and writes Reference Faces into the Local Reference Store. Deferred for the POC.
_Avoid_: sync, pull service.

**Local Reference Store**:
The on-machine database (SQLite) of Reference Faces — written by the Sync Service, read by the Face Auth Service — so matching works offline at the logon screen.
_Avoid_: local db, local cache.
