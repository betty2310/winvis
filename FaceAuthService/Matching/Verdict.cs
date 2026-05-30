namespace FaceAuthService.Matching;

/// <summary>A Live Capture handed to the matcher. POC: the bytes are ignored.</summary>
public sealed record Frame(byte[] Data);

/// <summary>The Match Verdict: whether the Live Capture matched the Reference Face.</summary>
public sealed record MatchVerdict(bool IsMatch);

/// <summary>
/// The auth-core seam. Real face recognition will implement this later with no
/// change to its callers (pipe host, provisioner).
/// </summary>
public interface IVerdict
{
    MatchVerdict Evaluate(Frame frame);
}

/// <summary>
/// POC matcher: ignores the frame and returns a random pass/fail, so both the
/// login and error paths are observable on repeated attempts. The coin flip is
/// injectable so both outcomes are deterministically testable.
/// </summary>
public sealed class RandomVerdict : IVerdict
{
    private readonly Func<bool> _coin;

    public RandomVerdict() : this(() => Random.Shared.Next(2) == 0)
    {
    }

    public RandomVerdict(Func<bool> coin) => _coin = coin;

    public MatchVerdict Evaluate(Frame frame) => new MatchVerdict(_coin());
}
