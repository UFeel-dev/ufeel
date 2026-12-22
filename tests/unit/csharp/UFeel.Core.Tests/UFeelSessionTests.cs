namespace UFeel.Core.Tests;

public class UFeelSessionTests
{
    [Fact]
    public void LatestIsUpdatedWithoutSnapshotSubscribers()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.Start();

        Assert.True(TestEnvironment.Eventually(() =>
        {
            session.Demand.Request(DetectionType.Emotions);
            return session.Latest.Sequence > 0 && session.Latest.Emotions.FacePresent;
        }));
        Assert.True(session.Latest.FrameAvailable);
        Assert.NotNull(session.Latest.Emotions.Face);
    }

    [Fact]
    public void ResultsCarryTheirCaptureTimeAndProcessingTime()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        Assert.False(session.Latest.EmotionsTiming.HasResult);
        long started = Clock.Now;
        session.Demand.Pin(DetectionType.Emotions);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.EmotionsTiming.HasResult));
        FeatureTiming timing = session.Latest.EmotionsTiming;
        Assert.True(timing.CapturedAt >= started);
        Assert.True(timing.ProcessingTime > TimeSpan.Zero);
        Assert.False(session.Latest.HeartRateTiming.HasResult);
    }

    [Fact]
    public void PinnedHandTrackingPublishesTheHand()
    {
        using UFeelSession session = new(TestEnvironment.HandVideoProcessor());
        session.Demand.Pin(DetectionType.HandTracking);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.HandTracking.IsValid));
        Assert.True(session.Latest.HandTrackingTiming.HasResult);
        Assert.Equal(Handedness.Left, session.Latest.HandTracking.Primary?.Handedness);
        Assert.Contains("Left hand", UFeelText.HandTracking(session.Latest.HandTracking));
    }

    [Fact]
    public void PinnedBodyTrackingPublishesTheBody()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.Demand.Pin(DetectionType.BodyTracking);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.BodyTracking.IsValid));
        Assert.True(session.Latest.BodyTrackingTiming.HasResult);
        Assert.Contains("Left arm", UFeelText.BodyTracking(session.Latest.BodyTracking));
    }

    [Fact]
    public void MissingCameraIsReportedWhileItIsReopened()
    {
        UFeelPackageLayout layout = TestEnvironment.Layout;
        using UFeelSession session = new(new UFeelProcessor(layout.ModelDirectory, null, FrameSource.Camera(99)));
        session.Demand.Pin(DetectionType.Emotions);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.FrameStatus == UFeelStatus.CameraUnavailable));
        Assert.Equal("Camera unavailable, reconnecting", session.Latest.Message);
        Assert.False(session.Latest.FrameAvailable);
    }

    [Fact]
    public void ThrowingSubscriberDoesNotStopTheSession()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.SnapshotPublished += _ => throw new InvalidOperationException("subscriber failure");
        session.Demand.Pin(DetectionType.EyeTracking);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.Sequence > 5));
    }

    [Fact]
    public async Task SpeechModelIsSwappedOnTheSessionThread()
    {
        UFeelPackageLayout layout = TestEnvironment.Layout;
        string english = Assert.IsType<string>(layout.SpeechModelPathFor(SpeechLanguage.English));
        using UFeelSession session = new(TestEnvironment.ExternalProcessor(withSpeech: true));
        session.Start();

        Assert.True(await session.SetSpeechModelAsync(english));
        Assert.Equal(SpeechToTextStatus.Disabled, session.Latest.SpeechToText.Status);
        Assert.False(await session.SetSpeechModelAsync(Path.Combine(layout.ModelDirectory, "missing-speech-model")));
    }

    [Fact]
    public async Task SpeechWordsAndEndpointerAreSetOnTheSessionThread()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor(withSpeech: true));
        session.Start();

        Assert.True(await session.IsSpeechWordKnownAsync("porte"));
        Assert.True(await session.SetSpeechEndpointerAsync(new SpeechEndpointer(SpeechEndpointerMode.Fast, 0.3f)));
        Assert.False(session.TryDequeueSpeechUtterance(out _));
        session.ClearSpeechUtterances();
    }

    [Fact]
    public void UnsupportedFeaturesAreReportedBeforeStarting()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());

        Assert.Equal(0, session.Latest.Sequence);
        Assert.False(session.SupportedFeatures.Includes(DetectionType.SpeechToText));
        Assert.Equal(SpeechToTextStatus.UnsupportedFeature, session.Latest.SpeechToText.Status);
    }

    [Fact]
    public void SubmittedFramesOfAnExternalSourceAreProcessed()
    {
        using UFeelProcessor video = TestEnvironment.FaceVideoProcessor();
        Assert.Equal(UFeelStatus.Ok, video.UpdateFrame());
        FrameData face = Assert.IsType<FrameData>(video.GetFrame());
        FrameData copy = new(face.Data.ToArray(), face.Width, face.Height, face.Channels, face.Stride);

        using UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Demand.Pin(DetectionType.Emotions);
        session.Start();
        Assert.True(TestEnvironment.Eventually(() => session.Latest.Sequence > 0));
        Assert.False(session.Latest.FrameAvailable);

        session.SubmitFrame(copy);

        Assert.True(TestEnvironment.Eventually(() => session.Latest.Emotions.FacePresent));
        Assert.True(session.Latest.FrameAvailable);
    }
}
