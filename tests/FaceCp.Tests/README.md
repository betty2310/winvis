# FaceCp.Tests — native unit tests (GoogleTest)

Unit tests for the C++ **deep modules** of [FaceCp](../../FaceCp/README.md), run
as a console exe. These are the finicky, security-critical pieces that must stay
correct as the product grows, so they're tested through their public interfaces.

## What's covered (17 tests)

| File | Module under test | Asserts |
|---|---|---|
| `credential_serializer_test.cpp` | `CredentialSerializer` | the packed `KERB_INTERACTIVE_UNLOCK_LOGON` decodes back to the expected username / password / domain, message type (logon vs unlock), a tight in-bounds buffer, and offsets that survive a copy |
| `pipe_protocol_test.cpp` | `PipeProtocol` codec | Request/Response round-trip, the exact little-endian-prefix + UTF-8 wire format, non-ASCII (Vietnamese), and rejection of short / truncated / invalid / unknown frames |
| `main.cpp` | — | GoogleTest entry point |

**Not** here (integration / manual, see [INSTALL](../../docs/INSTALL.md)): the COM
Provider/Credential classes, the pipe transport, and the actual logon — they need
a real secure-desktop session.

## Run

```powershell
tools\run-cpp-tests.cmd tests\FaceCp.Tests\FaceCp.Tests.vcxproj          # Debug
tools\run-cpp-tests.cmd tests\FaceCp.Tests\FaceCp.Tests.vcxproj Release
```

The helper wraps `vcvars64` + MSBuild (toolset v145, x64), then runs the exe and
prints the GoogleTest report. The project compiles the module sources directly
from `../../FaceCp/` — it does **not** link the DLL, so the modules are tested in
isolation.

## How the test toolchain is wired

GoogleTest comes from the **`google-testmock`** NuGet package (v1.16), which ships
gtest/gmock **as source** and compiles it into the test exe. We use it instead of
the plain `googletest` package on purpose: that one ships only **v140/v141**
prebuilt libs and won't link against the installed **v145** toolset. The package
restores to `packages/` (git-ignored) and is referenced via `packages.config` +
the `.targets` import in the `.vcxproj`.

## Add a test

- New case for an existing module: add a `TEST(Suite, Name) { ... }` to the
  matching `*_test.cpp`. Rebuild/run with the helper above.
- New module: create `xxx_test.cpp`, add it (and the module's `.cpp`) to
  `FaceCp.Tests.vcxproj` under `<ItemGroup><ClCompile .../>`.

Follow the red→green→refactor loop: write the failing test first.
