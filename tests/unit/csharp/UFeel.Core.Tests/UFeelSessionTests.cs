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
    public void AnObserverThatNeedsNoFramesLeavesTheCameraAlone()
    {
        CountingObserver observer = new();
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor(), frameObserver: observer);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => observer.Frames > 0));

        observer.NeedsFrames = false;
        Assert.True(TestEnvironment.Eventually(observer.IsQuiet));

        session.Demand.Pin(DetectionType.Emotions);
        int frames = observer.Frames;
        Assert.True(TestEnvironment.Eventually(() => observer.Frames > frames));
    }

    private sealed class CountingObserver : IFrameObserver
    {
        private volatile bool needsFrames = true;
        private int frames;

        public bool NeedsFrames
        {
            get => needsFrames;
            set => needsFrames = value;
        }

        public int Frames => Volatile.Read(ref frames);

        public bool IsQuiet()
        {
            int before = Frames;
            Thread.Sleep(300);
            return Frames == before;
        }

        public void OnFrameCaptured(UFeelProcessor processor) => Interlocked.Increment(ref frames);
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

    [Fact]
    public async Task ADisposedSessionIgnoresFramesAndCancelsCommands()
    {
        UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Start();
        session.Dispose();
        session.Dispose();

        session.SubmitFrame(new FrameData(new byte[12], 2, 2, 3, 6));
        await Assert.ThrowsAsync<TaskCanceledException>(() => session.ExecuteAsync(_ => true));
    }

    [Fact]
    public async Task SpeechIsHeardOnlyWhileItIsEnabled()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor(withSpeech: true));
        session.Start();

        await session.SetSpeechToTextEnabledAsync(true);
        await session.SetSpeechToTextEnabledAsync(true);
        Assert.True(session.IsSpeechToTextEnabled);
        Assert.True(TestEnvironment.Eventually(() => session.Latest.SpeechToText.Status == SpeechToTextStatus.NoSpeech));

        await session.SetSpeechToTextEnabledAsync(false);
        Assert.False(session.IsSpeechToTextEnabled);
        Assert.Equal(SpeechToTextStatus.Disabled, session.Latest.SpeechToText.Status);
        Assert.False(session.Demand.Active(Clock.Now).Includes(DetectionType.SpeechToText));
    }

    [Fact]
    public async Task DisposingWhileListeningStopsTheMicrophone()
    {
        UFeelProcessor processor = TestEnvironment.ExternalProcessor(withSpeech: true);
        UFeelSession session = new(processor);
        session.Start();
        await session.SetSpeechToTextEnabledAsync(true);

        session.Dispose();

        Assert.Throws<ObjectDisposedException>(() => processor.GetSpeechToText());
    }

    [Fact]
    public async Task UnknownDevicesAreNotSelected()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor(withSpeech: true));
        session.MicrophonesChanged += () => { };
        session.Start();

        Assert.False(await session.SelectMicrophoneAsync("no such microphone"));
        Assert.True(await session.SelectMicrophoneAsync(string.Empty));
        Assert.Null(session.SelectedMicrophoneId);
        Assert.All(await session.GetMicrophonesAsync(), microphone => Assert.NotEmpty(microphone.Id));
        Assert.All(await session.GetCamerasAsync(), camera => Assert.NotEmpty(camera.Id));
        UFeelException error = await Assert.ThrowsAsync<UFeelException>(() => session.SelectCameraAsync("no such camera"));
        Assert.Equal(UFeelStatus.InvalidState, error.Status);
        Assert.Null(session.SelectedCameraId);
    }

    [Fact]
    public async Task AMissingCameraIsNotSelected()
    {
        UFeelPackageLayout layout = TestEnvironment.Layout;
        using UFeelSession session = new(new UFeelProcessor(layout.ModelDirectory, null, FrameSource.Camera(99)));
        session.Start();

        Assert.False(await session.SelectCameraAsync("no such camera"));
        Assert.Null(session.SelectedCameraId);
    }

    [Fact]
    public void ResultsAreClearedWhenNobodyReadsThem()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        const DetectionType features = DetectionType.Emotions | DetectionType.EyeTracking | DetectionType.HeartRate |
            DetectionType.HandTracking | DetectionType.BodyTracking | DetectionType.FaceRecognition;
        session.Demand.Pin(features);
        session.Start();
        Assert.True(TestEnvironment.Eventually(() => session.Latest.Emotions.FacePresent && session.Latest.BodyTracking.IsValid));

        session.Demand.Unpin(features);

        Assert.True(TestEnvironment.Eventually(() => !session.Latest.Emotions.FacePresent));
        Assert.Equal(BodyTrackingStatus.FrameUnavailable, session.Latest.BodyTracking.Status);
        Assert.Equal(EyeTrackingStatus.FrameUnavailable, session.Latest.EyeTracking.Status);
        Assert.False(session.Latest.EmotionsTiming.HasResult);
    }

    [Fact]
    public async Task AFailingCommandReachesOnlyItsCaller()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Start();

        await Assert.ThrowsAsync<InvalidOperationException>(
            () => session.ExecuteAsync(_ => throw new InvalidOperationException("command")));

        Assert.True(await session.ExecuteAsync(processor => processor.SupportedFeatures.Includes(DetectionType.Emotions)));
        await Assert.ThrowsAsync<ArgumentNullException>(() => session.ExecuteAsync((Action<UFeelProcessor>)null!));
        await Assert.ThrowsAsync<ArgumentNullException>(() => session.ExecuteAsync((Func<UFeelProcessor, bool>)null!));
        Assert.Throws<ArgumentNullException>(() => session.SubmitFrame(null!));
    }

    [Fact]
    public void AnUnusableFrameIsReported()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Demand.Pin(DetectionType.Emotions);
        session.Start();

        session.SubmitFrame(new FrameData(new byte[3], 640, 480, 3, 1920));

        Assert.True(TestEnvironment.Eventually(() => session.Latest.Message != null));
        Assert.False(session.Latest.FrameAvailable);
    }

    [Fact]
    public async Task ASessionCanBeDisposedFromItsOwnThread()
    {
        UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Start();

        await session.ExecuteAsync(_ => session.Dispose()).WaitAsync(TimeSpan.FromSeconds(5));

        session.Dispose();
        await Assert.ThrowsAnyAsync<Exception>(() => session.ExecuteAsync(_ => { })).WaitAsync(TimeSpan.FromSeconds(5));
    }

    [Fact]
    public async Task SpeechStaysUnsupportedAfterItIsTurnedOnAndOff()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());
        session.Start();

        await session.SetSpeechToTextEnabledAsync(true);
        await session.SetSpeechToTextEnabledAsync(false);

        Assert.Equal(SpeechToTextStatus.UnsupportedFeature, session.Latest.SpeechToText.Status);
    }
}
