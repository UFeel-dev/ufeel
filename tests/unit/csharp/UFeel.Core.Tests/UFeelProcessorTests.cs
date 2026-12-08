namespace UFeel.Core.Tests;

public class UFeelProcessorTests
{
    private static readonly string[] FrenchPhrases = { "ouvre la porte", "allume la lumière" };
    private static readonly string[] UnknownPhrases = { "qxzvwk" };
    private static readonly string[] OnePhrase = { "bonjour" };
    private static readonly string[] EnglishPhrases = { "open the door", "turn on the light" };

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
        error = Assert.Throws<UFeelException>(() => processor.SetSpeechModel("vosk-model"));
        Assert.Equal(UFeelStatus.UnsupportedFeature, error.Status);
    }

    [Fact]
    public void SpeechUtteranceApisWorkWithASpeechModel()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor(withSpeech: true);

        Assert.True(processor.IsSpeechWordKnown("porte"));
        Assert.True(processor.IsSpeechWordKnown("Porte"));
        Assert.False(processor.IsSpeechWordKnown("qxzvwk"));
        Assert.False(processor.IsSpeechWordKnown(" "));
        Assert.True(processor.SetSpeechEndpointer(new SpeechEndpointer(SpeechEndpointerMode.Fast, 0.25f)));
        Assert.Throws<ArgumentOutOfRangeException>(
            () => processor.SetSpeechEndpointer(new SpeechEndpointer(SpeechEndpointerMode.Default, 0f)));
        Assert.Null(processor.PollSpeechUtterance());
    }

    [Fact]
    public void SpeechUtteranceApisAreInertWithoutASpeechModel()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        Assert.False(processor.IsSpeechWordKnown("porte"));
        Assert.False(processor.SetSpeechEndpointer(new SpeechEndpointer(SpeechEndpointerMode.Fast, 0.25f)));
        Assert.Null(processor.PollSpeechUtterance());
    }

    [Fact]
    public void SpeechModelIsSwappedWithoutRecreatingTheProcessor()
    {
        UFeelPackageLayout layout = TestEnvironment.Layout;
        string english = Assert.IsType<string>(layout.SpeechModelPathFor(SpeechLanguage.English));
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor(withSpeech: true);

        Assert.True(processor.SetSpeechModel(english));
        Assert.True(processor.SetSpeechVocabulary(EnglishPhrases));
        Assert.False(processor.SetSpeechModel(Path.Combine(layout.ModelDirectory, "missing-speech-model")));
        Assert.Throws<ArgumentException>(() => processor.SetSpeechModel(" "));
        Assert.Equal(DetectionTypes.All, processor.SupportedFeatures);
    }

    [Fact]
    public void MissingVideoFileFailsCreationWithTheReason()
    {
        List<(UFeelLogLevel Level, string Message)> messages = new();
        UFeelLog.SetHandler((level, message) => messages.Add((level, message)));
        try
        {
            InvalidOperationException error = Assert.Throws<InvalidOperationException>(() => new UFeelProcessor(
                TestEnvironment.Layout.ModelDirectory, null, FrameSource.VideoFile("missing-video.avi")));

            Assert.Contains("Cannot open the video file 'missing-video.avi'", error.Message, StringComparison.Ordinal);
        }
        finally
        {
            UFeelLog.SetHandler(null);
        }

        Assert.Contains(messages, m => m.Level == UFeelLogLevel.Error && m.Message.StartsWith("ufeel_create failed", StringComparison.Ordinal));
    }

    [Fact]
    public void HeartRatePairingCodesAreValidated()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        processor.SetHeartRatePairingCode("4821");
        processor.SetHeartRatePairingCode(null);
        UFeelException error = Assert.Throws<UFeelException>(() => processor.SetHeartRatePairingCode("48:21"));
        Assert.Equal(UFeelStatus.InvalidArgument, error.Status);
    }

    [Fact]
    public void CamerasAreSelectedOnlyForACameraSource()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();

        Assert.All(processor.GetCameras(), camera => Assert.False(string.IsNullOrEmpty(camera.Id)));
        UFeelException error = Assert.Throws<UFeelException>(() => processor.SelectCamera(null));
        Assert.Equal(UFeelStatus.InvalidState, error.Status);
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
