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
    public void LightModeKeepsOverrides()
    {
        FeatureScheduler scheduler = FeatureScheduler.CreateDefault();
        scheduler.Mode = PerformanceMode.Light;
        scheduler.SetOverride(DetectionType.Emotions, TimeSpan.Zero);

        Assert.Equal(DetectionType.Emotions, scheduler.GetDue(At(0), DetectionType.Emotions));
        Assert.Equal(DetectionType.Emotions, scheduler.GetDue(At(1), DetectionType.Emotions));
    }

    private static long At(int milliseconds) => milliseconds * Stopwatch.Frequency / 1000;
}
