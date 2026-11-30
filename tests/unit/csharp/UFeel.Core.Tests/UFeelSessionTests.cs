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
    public void ThrowingSubscriberDoesNotStopTheSession()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.SnapshotPublished += _ => throw new InvalidOperationException("subscriber failure");
        session.Demand.Pin(DetectionType.EyeTracking);
        session.Start();

        Assert.True(TestEnvironment.Eventually(() => session.Latest.Sequence > 5));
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
