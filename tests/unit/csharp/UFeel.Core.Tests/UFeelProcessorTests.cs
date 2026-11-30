namespace UFeel.Core.Tests;

public class UFeelProcessorTests
{
    private static readonly string[] FrenchPhrases = { "ouvre la porte", "allume la lumière" };
    private static readonly string[] UnknownPhrases = { "qxzvwk" };
    private static readonly string[] OnePhrase = { "bonjour" };

    [Fact]
    public void SpeechIsSupportedOnlyWithASpeechModel()
    {
        using UFeelProcessor withSpeech = TestEnvironment.ExternalProcessor(withSpeech: true);
        using UFeelProcessor withoutSpeech = TestEnvironment.ExternalProcessor();

        Assert.Equal(DetectionTypes.All, withSpeech.SupportedFeatures);
        Assert.Equal(DetectionTypes.All & ~DetectionType.SpeechToText, withoutSpeech.SupportedFeatures);
    }

    [Fact]
    public void SpeechVocabularyKeepsOnlyRecognizablePhrases()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor(withSpeech: true);

        Assert.True(processor.SetSpeechVocabulary(FrenchPhrases));
        Assert.False(processor.SetSpeechVocabulary(UnknownPhrases));
        Assert.True(processor.SetSpeechVocabulary(Array.Empty<string>()));
        processor.SetSpeechClearDelay(TimeSpan.FromMilliseconds(1500));
        Assert.Throws<ArgumentOutOfRangeException>(() => processor.SetSpeechClearDelay(TimeSpan.FromSeconds(-1)));
    }

    [Fact]
    public void SpeechSettingsFailWithoutASpeechModel()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        UFeelException error = Assert.Throws<UFeelException>(() => processor.SetSpeechVocabulary(OnePhrase));
        Assert.Equal(UFeelStatus.UnsupportedFeature, error.Status);
    }

    [Fact]
    public void MissingVideoFileFailsCreation()
    {
        Assert.Throws<InvalidOperationException>(() => new UFeelProcessor(
            TestEnvironment.Layout.ModelDirectory, null, FrameSource.VideoFile("missing-video.avi")));
    }

    [Fact]
    public void InvalidFrameSourcesAreRejected()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => FrameSource.Camera(-1));
        Assert.Throws<ArgumentException>(() => FrameSource.VideoFile(" "));
    }

    [Fact]
    public void FaceFrameReportsProbabilitiesAndTheFaceBox()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();

        Assert.Equal(UFeelStatus.Ok, processor.UpdateFrame());
        Assert.Equal(UFeelStatus.Ok, processor.UpdateFromCurrentFrame(DetectionType.Emotions));
        EmotionResult emotions = processor.GetEmotions();

        Assert.True(emotions.FacePresent);
        FaceBox face = Assert.NotNull(emotions.Face);
        Assert.InRange(face.X, 0F, 1F);
        Assert.InRange(face.X + face.Width, 0F, 1F);
        Assert.True(face.Width > 0F && face.Height > 0F);
        Assert.Contains("happy", emotions.Probabilities.Keys);
        Assert.Equal(1F, emotions.Probabilities.Values.Sum(), 2);
    }

    [Fact]
    public void ExternalFramesAreProcessedAfterSetFrame()
    {
        using UFeelProcessor video = TestEnvironment.FaceVideoProcessor();
        Assert.Equal(UFeelStatus.Ok, video.UpdateFrame());
        FrameData face = Assert.IsType<FrameData>(video.GetFrame());

        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();
        Assert.Equal(UFeelStatus.InvalidFrame, processor.UpdateFrame());
        Assert.Equal(UFeelStatus.Ok, processor.SetFrame(face));
        Assert.Equal(UFeelStatus.Ok, processor.UpdateFromCurrentFrame(DetectionType.Emotions | DetectionType.EyeTracking));

        Assert.True(processor.GetEmotions().FacePresent);
        Assert.NotEqual(EyeTrackingStatus.FaceUnavailable, processor.GetEyeTracking().Status);
    }
}
