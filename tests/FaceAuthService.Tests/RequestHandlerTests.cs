using FaceAuthService.Credentials;
using FaceAuthService.Ipc;
using FaceAuthService.Matching;
using FaceAuthService.Service;

namespace FaceAuthService.Tests;

// The service's orchestration core. A match yields the provisioned credential; a
// non-match (or a match with no configured credential) yields ok=false with a
// reason for the tile -- never a credential.
public class RequestHandlerTests
{
    private sealed class StubCamera : ICameraCapture
    {
        public Frame Capture() => new(Array.Empty<byte>());
    }

    private static RequestHandler Build(bool isMatch, FaceAuthOptions options) =>
        new(new StubCamera(), new RandomVerdict(() => isMatch), new CredentialProvisioner(options));

    private static readonly FaceAuthOptions ConfiguredAccount =
        new() { Username = ".\\TestUser", Password = "Passw0rd!" };

    [Fact]
    public void A_match_returns_the_provisioned_credential()
    {
        var handler = Build(isMatch: true, ConfiguredAccount);

        var response = handler.Handle(new Request(Scenario.Logon));

        Assert.Equal(new Response(true, ".\\TestUser", "Passw0rd!"), response);
    }

    [Fact]
    public void A_non_match_returns_a_failure_with_a_reason_and_no_credential()
    {
        var handler = Build(isMatch: false, ConfiguredAccount);

        var response = handler.Handle(new Request(Scenario.Logon));

        Assert.False(response.Ok);
        Assert.False(string.IsNullOrEmpty(response.Reason));
        Assert.Null(response.Username);
        Assert.Null(response.Password);
    }

    [Fact]
    public void A_match_without_a_configured_credential_fails_cleanly()
    {
        var handler = Build(isMatch: true, new FaceAuthOptions());

        var response = handler.Handle(new Request(Scenario.Unlock));

        Assert.False(response.Ok);
        Assert.False(string.IsNullOrEmpty(response.Reason));
        Assert.Null(response.Username);
    }
}
