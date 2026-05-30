# Two components, two languages: a C++ Credential Provider DLL and a C# service

The logon-screen piece is a **C++ in-proc COM DLL** (a Credential Provider *must* be native COM loaded into `LogonUI.exe`; C# there is unsupported and fragile) and is kept thin. All real work — camera, Match Verdict, secrets, and later the matcher and the Local Reference Store — lives in a separate **C#/.NET LocalSystem Windows Service**, chosen so we can host OpenCV and SQLite with good tooling. The two talk over a **neutral named-pipe protocol** (length-prefixed JSON) because they share neither a binary nor a runtime.

## Consequences

- The IPC message contract is implemented **twice** (once per language) and must be kept in sync; the canonical shapes live in [docs/STRUCTURE.md](../STRUCTURE.md).
- This is the reason a single face sign-in crosses a **process and session boundary** (CP in the LogonUI session ↔ service in session 0).
- Hard to reverse — you don't rewrite a Credential Provider across languages casually — so the split is deliberate, not incidental.
