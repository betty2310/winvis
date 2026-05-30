# FaceAuthService.Tests — service unit tests (xUnit)

Unit tests for the C# **deep modules** of
[FaceAuthService](../../FaceAuthService/README.md). They exercise the modules
through their public interfaces with fakes/injected randomness — no camera, no
pipe, no Windows Service — so they're fast and deterministic.

## What's covered (21 tests)

| File | Module under test | Asserts |
|---|---|---|
| `PipeProtocolTests.cs` | `Ipc.PipeProtocol` | Request/Response round-trip, exact LE-prefix + compact-UTF-8 wire format, non-ASCII, reject short / truncated / invalid / unknown — the cross-language contract, locked from the C# side |
| `VerdictTests.cs` | `Matching.RandomVerdict` (`IVerdict`) | match/no-match driven by an injected coin, frame ignored (POC), and the default RNG produces both outcomes |
| `CredentialProvisionerTests.cs` | `Credentials.CredentialProvisioner` | configured → the expected `Credential`; missing/garbled config → `null` (fails cleanly, never throws) |
| `RequestHandlerTests.cs` | `Service.RequestHandler` | a match yields the provisioned credential; a non-match (or match without config) yields a reason and **no** credential |

**Not** here (integration / manual): `CameraCapture` (binds a real device) and
`FaceAuthPipeServer` (the pipe + SYSTEM ACL) — verified by running the service,
see [INSTALL](../../docs/INSTALL.md).

## Run

```powershell
dotnet test tests\FaceAuthService.Tests
dotnet test tests\FaceAuthService.Tests --filter "FullyQualifiedName~VerdictTests"
```

Targets `net10.0-windows` because it references the service project. It pulls in
the service's dependencies (incl. OpenCvSharp) transitively, but never loads the
native camera code — the tests don't touch `CameraCapture`.

## Add a test

Add a `[Fact]` (or `[Theory]` + `[InlineData]`) to the matching `*Tests.cs`, or a
new `XxxTests.cs` class. Inject fakes for collaborators (see `StubCamera` in
`RequestHandlerTests.cs`, the injectable coin in `VerdictTests.cs`). Write the
failing test first (red → green → refactor).
