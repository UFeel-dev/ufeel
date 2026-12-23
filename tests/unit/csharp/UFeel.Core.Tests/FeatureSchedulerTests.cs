using System.Diagnostics;

namespace UFeel.Tests;

public sealed class FeatureSchedulerTests
{
    private const DetectionType Motion = DetectionType.HandTracking | DetectionType.BodyTracking;

    [Fact]
    public void LightModeRunsTheCostlyFeaturesLessOften()
    {
        FeatureScheduler scheduler = FeatureScheduler.CreateDefault();
        scheduler.GetDue(At(0), Motion);

        scheduler.Mode = PerformanceMode.Light;

        Assert.Equal(DetectionType.None, scheduler.GetDue(At(33), Motion));
        Assert.Equal(Motion, scheduler.GetDue(At(66), Motion));

        scheduler.Mode = PerformanceMode.Full;

        Assert.Equal(Motion, scheduler.GetDue(At(99), Motion));
    }

    [Fact]
    public void EyeTrackingFollowsTheCameraExceptInLightMode()
    {
        Assert.InRange(EyeTrackingRuns(PerformanceMode.Full), 25, 30);
        Assert.InRange(EyeTrackingRuns(PerformanceMode.Light), 13, 16);
    }

    [Fact]
    public void LightModeKeepsOverrides()
    {
        FeatureScheduler scheduler = FeatureScheduler.CreateDefault();
        scheduler.Mode = PerformanceMode.Light;
        scheduler.SetOverride(DetectionType.Emotions, TimeSpan.Zero);

        Assert.Equal(DetectionType.Emotions, scheduler.GetDue(At(0), DetectionType.Emotions));
        Assert.Equal(DetectionType.Emotions, scheduler.GetDue(At(1), DetectionType.Emotions));
    }

    private static int EyeTrackingRuns(PerformanceMode mode)
    {
        FeatureScheduler scheduler = FeatureScheduler.CreateDefault();
        scheduler.Mode = mode;
        int eyes = 0;
        int emotions = 0;
        for (int frame = 0; frame < 30; frame++)
        {
            DetectionType due = scheduler.GetDue(At(frame * 33), DetectionType.EyeTracking | DetectionType.Emotions);
            eyes += due == DetectionType.EyeTracking ? 1 : 0;
            emotions += due == DetectionType.Emotions ? 1 : 0;
        }

        Assert.InRange(emotions, 2, 4);
        return eyes;
    }

    private static long At(int milliseconds) => milliseconds * Stopwatch.Frequency / 1000;
}
