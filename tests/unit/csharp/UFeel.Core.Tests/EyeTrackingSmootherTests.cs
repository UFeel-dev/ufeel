using System.Diagnostics;

namespace UFeel.Core.Tests;

public class EyeTrackingSmootherTests
{
    private readonly EyeTrackingSmoother smoother = new();

    [Fact]
    public void MovesTowardANewPositionOverTime()
    {
        Assert.Equal(0F, smoother.Smooth(At(0F), Milliseconds(0)).EstimatedX);

        float early = smoother.Smooth(At(1F), Milliseconds(30)).EstimatedX;
        float later = smoother.Smooth(At(1F), Milliseconds(400)).EstimatedX;

        Assert.InRange(early, 0.25F, 0.40F);
        Assert.InRange(later, 0.98F, 1F);
    }

    [Fact]
    public void KeepsEverythingButThePosition()
    {
        smoother.Smooth(At(0F), Milliseconds(0));

        EyeTrackingResult smoothed = smoother.Smooth(At(1F), Milliseconds(30));

        Assert.Equal(EyeTrackingStatus.Valid, smoothed.Status);
        Assert.Equal(0.8F, smoothed.Confidence);
        Assert.Equal(EyeTrackingDirection.Left, smoothed.Directions);
        Assert.Equal(7U, smoothed.BlinkCount);
        Assert.True(smoothed.IsTracked);
    }

    [Theory]
    [InlineData(600)]
    [InlineData(0)]
    public void JumpsAfterAGapOrWithoutElapsedTime(int milliseconds)
    {
        smoother.Smooth(At(0F), Milliseconds(0));

        Assert.Equal(1F, smoother.Smooth(At(1F), Milliseconds(milliseconds)).EstimatedX);
    }

    [Fact]
    public void JumpsAfterTheGazeWasLost()
    {
        smoother.Smooth(At(0F), Milliseconds(0));
        EyeTrackingResult lost = smoother.Smooth(
            EyeTrackingResult.Unavailable(EyeTrackingStatus.FaceUnavailable), Milliseconds(30));

        Assert.Equal(EyeTrackingStatus.FaceUnavailable, lost.Status);
        Assert.Equal(1F, smoother.Smooth(At(1F), Milliseconds(60)).EstimatedX);
    }

    private static long Milliseconds(int value) => value * Stopwatch.Frequency / 1000;

    private static EyeTrackingResult At(float x)
    {
        return new EyeTrackingResult(
            EyeTrackingStatus.Valid, x, x, 0F, 0F, 0.8F, EyeTrackingDirection.Left, eyeState: EyeState.Tracked, blinkCount: 7);
    }
}
