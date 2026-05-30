using FaceAuthService.Matching;

namespace FaceAuthService.Tests;

// The Verdict seam is what the future real matcher must satisfy. These tests pin
// the POC behavior: a well-formed verdict, both outcomes reachable, and the frame
// ignored (for now).
public class VerdictTests
{
    private static readonly Frame AnyFrame = new(Array.Empty<byte>());

    [Fact]
    public void Evaluate_returns_match_when_the_coin_comes_up_true()
    {
        var verdict = new RandomVerdict(() => true);

        Assert.True(verdict.Evaluate(AnyFrame).IsMatch);
    }

    [Fact]
    public void Evaluate_returns_no_match_when_the_coin_comes_up_false()
    {
        var verdict = new RandomVerdict(() => false);

        Assert.False(verdict.Evaluate(AnyFrame).IsMatch);
    }

    [Fact]
    public void Evaluate_ignores_the_frame_in_the_poc()
    {
        var alwaysMatch = new RandomVerdict(() => true);

        Assert.True(alwaysMatch.Evaluate(new Frame(new byte[] { 1, 2, 3 })).IsMatch);
        Assert.True(alwaysMatch.Evaluate(new Frame(Array.Empty<byte>())).IsMatch);
    }

    [Fact]
    public void Default_matcher_produces_both_outcomes()
    {
        var verdict = new RandomVerdict();

        var outcomes = Enumerable.Range(0, 200).Select(_ => verdict.Evaluate(AnyFrame).IsMatch).ToList();

        Assert.Contains(true, outcomes);
        Assert.Contains(false, outcomes);
    }
}
