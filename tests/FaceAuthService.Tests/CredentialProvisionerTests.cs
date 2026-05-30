using FaceAuthService.Credentials;

namespace FaceAuthService.Tests;

// The Credential Provisioner turns service config into the credential replayed on
// a match. It must fail cleanly (null), never throw, on missing/garbled config.
public class CredentialProvisionerTests
{
    [Fact]
    public void Provision_returns_the_configured_credential()
    {
        var provisioner = new CredentialProvisioner(
            new FaceAuthOptions { Username = ".\\TestUser", Password = "Passw0rd!" });

        Assert.Equal(new Credential(".\\TestUser", "Passw0rd!"), provisioner.Provision());
    }

    [Theory]
    [InlineData(null, "Passw0rd!")]   // missing username
    [InlineData("", "Passw0rd!")]     // empty username
    [InlineData(".\\TestUser", null)] // missing password
    public void Provision_returns_null_for_incomplete_config(string? username, string? password)
    {
        var provisioner = new CredentialProvisioner(
            new FaceAuthOptions { Username = username, Password = password });

        Assert.Null(provisioner.Provision());
    }
}
