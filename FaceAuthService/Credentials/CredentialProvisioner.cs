namespace FaceAuthService.Credentials;

/// <summary>The credential the service replays to the CP on a successful match.</summary>
public sealed record Credential(string Username, string Password);

/// <summary>Bound from the service config (appsettings: section "FaceAuth").</summary>
public sealed class FaceAuthOptions
{
    public string? Username { get; set; }
    public string? Password { get; set; }
}

/// <summary>
/// Yields the hardcoded credential from config on a pass. Missing or garbled
/// config fails cleanly (returns null) rather than throwing -- the orchestrator
/// then answers the CP with ok=false instead of crashing the service.
/// </summary>
public sealed class CredentialProvisioner
{
    private readonly FaceAuthOptions _options;

    public CredentialProvisioner(FaceAuthOptions options) => _options = options;

    public Credential? Provision()
    {
        if (string.IsNullOrEmpty(_options.Username) || _options.Password is null)
        {
            return null;
        }
        return new Credential(_options.Username, _options.Password);
    }
}
