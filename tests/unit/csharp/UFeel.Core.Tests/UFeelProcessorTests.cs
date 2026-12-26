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
    public void ReadingSpeechWithoutASpeechModelReportsItAsUnsupported()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        SpeechToTextResult result = processor.GetSpeechToText();

        Assert.Equal(SpeechToTextStatus.UnsupportedFeature, result.Status);
        Assert.Empty(result.Text);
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
        Affect affect = Assert.NotNull(emotions.Affect);
        Assert.Equal(AffectSource.Model, affect.Source);
        Assert.InRange(affect.Valence, 0.1F, 1F);
        Assert.InRange(affect.Arousal, -1F, 1F);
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

    [Fact]
    public void HandFrameReportsTheTrackedHand()
    {
        using UFeelProcessor processor = TestEnvironment.HandVideoProcessor();
        processor.SetHandTrackingMaxHands(1);

        Assert.Equal(UFeelStatus.Ok, processor.UpdateFrame());
        Assert.Equal(UFeelStatus.Ok, processor.UpdateFromCurrentFrame(DetectionType.HandTracking));
        HandTrackingResult result = processor.GetHandTracking();

        Assert.True(result.IsValid);
        Hand hand = Assert.Single(result.Hands);
        Assert.Same(hand, result.Primary);
        Assert.Same(hand, result.Find(Handedness.Left));
        Assert.Null(result.Find(Handedness.Right));
        Assert.Equal(HandLandmark.Count, hand.Landmarks.Count);
        Assert.Equal(HandLandmark.Count, hand.WorldLandmarks.Count);
        Assert.Equal(5, hand.FingerCurl.Count);
        Assert.Equal(0.456F, hand.Landmarks[HandLandmark.Wrist].X, 0.02F);
        Assert.Equal(0.864F, hand.Landmarks[HandLandmark.Wrist].Y, 0.03F);
        Assert.True(hand.IsExtended(HandFingers.Index));
        Assert.InRange(hand.PointerX, 0F, 1F);
        Assert.False(hand.IsPinching);
    }

    [Fact]
    public void FaceFrameReportsTheTrackedBody()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();

        Assert.Equal(BodyTrackingStatus.BodyUnavailable, processor.GetBodyTracking().Status);
        Assert.Equal(UFeelStatus.Ok, processor.UpdateFrame());
        Assert.Equal(UFeelStatus.Ok, processor.UpdateFromCurrentFrame(DetectionType.BodyTracking));
        BodyTrackingResult result = processor.GetBodyTracking();

        Assert.True(result.IsValid);
        Body body = Assert.IsType<Body>(result.Body);
        Assert.Equal(BodyLandmark.Count, body.Landmarks.Count);
        Assert.Equal(BodyLandmark.Count, body.WorldLandmarks.Count);
        Assert.Equal(0.44F, body.Landmarks[BodyLandmark.Nose].X, 0.04F);
        Assert.True(body.Landmarks[BodyLandmark.Nose].Visibility > 0.9F);
        Assert.Equal(0.59F, body.PositionX, 0.04F);
        Assert.InRange(body.LeftArm.Angle, -45F, 45F);
    }

    [Fact]
    public void HandSettingsAreValidated()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        processor.SetHandTrackingMaxHands(2);
        processor.SetHandTrackingPointerArea(new FaceBox(0F, 0F, 1F, 1F));
        Assert.Equal(
            UFeelStatus.InvalidArgument,
            Assert.Throws<UFeelException>(() => processor.SetHandTrackingMaxHands(3)).Status);
        Assert.Equal(
            UFeelStatus.InvalidArgument,
            Assert.Throws<UFeelException>(() => processor.SetHandTrackingPointerArea(new FaceBox(0.5F, 0F, 1F, 1F))).Status);
        Assert.Equal(HandTrackingStatus.HandUnavailable, processor.GetHandTracking().Status);
        Assert.Empty(processor.GetHandTracking().Hands);
    }

    [Fact]
    public void FramesAreCopiedInBgra()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();
        Assert.False(processor.TryGetFrameSize(out _, out _));
        Assert.Null(processor.GetFrame());

        Assert.Equal(UFeelStatus.Ok, processor.UpdateFrame());
        FrameData frame = Assert.IsType<FrameData>(processor.GetFrame());
        Assert.True(processor.TryGetFrameSize(out int width, out int height));
        byte[] bgra = new byte[width * height * 4];
        System.Runtime.InteropServices.GCHandle pinned = System.Runtime.InteropServices.GCHandle.Alloc(
            bgra, System.Runtime.InteropServices.GCHandleType.Pinned);
        try
        {
            Assert.True(processor.TryCopyFrameBgra(pinned.AddrOfPinnedObject(), width * 4, width, height));
            Assert.False(processor.TryCopyFrameBgra(pinned.AddrOfPinnedObject(), width * 4, width + 1, height));
        }
        finally
        {
            pinned.Free();
        }

        Assert.Equal((frame.Width, frame.Height), (width, height));
        Assert.Equal(frame.Data.Span[..3].ToArray(), bgra[..3]);
        Assert.Equal(byte.MaxValue, bgra[3]);
    }

    [Fact]
    public void AFrameCanBeProcessedWithoutBeingKept()
    {
        using UFeelProcessor video = TestEnvironment.FaceVideoProcessor();
        Assert.Equal(UFeelStatus.Ok, video.UpdateFrame());
        FrameData face = Assert.IsType<FrameData>(video.GetFrame());
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        Assert.Equal(UFeelStatus.Ok, processor.UpdateFromFrame(DetectionType.Emotions, face));

        Assert.True(processor.GetEmotions().FacePresent);
        Assert.Throws<ArgumentNullException>(() => processor.UpdateFromFrame(DetectionType.Emotions, null!));
        Assert.Throws<ArgumentNullException>(() => processor.SetFrame(null!));
    }

    [Fact]
    public void AnImageFeatureReadsTheNextFrameItself()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();

        Assert.Equal(UFeelStatus.Ok, processor.Update(DetectionType.Emotions));

        Assert.True(processor.GetEmotions().FacePresent);
    }

    [Fact]
    public void EyeTrackingSettingsNeedACalibration()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        processor.SetEyeTrackingHeadWeight(0.5F);
        Assert.Throws<UFeelException>(() => processor.SetEyeTrackingHeadWeight(float.NaN));
        Assert.False(processor.CorrectEyeTrackingDrift(0.5F, 0.5F));
        processor.ResetEyeTrackingDriftCorrection();
        Assert.Throws<UFeelException>(() => processor.SetEyeTrackingCalibrationTarget(0.5F, 0.5F));
        Assert.False(processor.LoadEyeTrackingCalibrationProfile("missing.txt"));
        Assert.Throws<ArgumentException>(() => processor.LoadEyeTrackingCalibrationProfile(" "));
    }

    [Fact]
    public void ACalibrationWithoutSamplesFails()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        processor.BeginEyeTrackingCalibration();
        processor.SetEyeTrackingCalibrationTarget(0.5F, 0.5F);
        Assert.Equal(0, processor.GetEyeTrackingCalibrationProgress().SamplesForCurrentTarget);
        Assert.False(processor.FinishEyeTrackingCalibration());
        Assert.NotEqual(
            EyeTrackingCalibrationFailureReason.None,
            processor.GetEyeTrackingCalibrationDiagnostics().FailureReason);

        Assert.True(processor.BeginEmotionCalibration());
        processor.SetEmotionCalibrationTarget(EmotionType.Happy);
        Assert.False(processor.GetEmotionCalibrationProgress().CurrentTargetComplete);
        Assert.False(processor.FinishEmotionCalibration());
        Assert.NotEqual(EmotionCalibrationFailureReason.None, processor.GetEmotionCalibrationDiagnostics().FailureReason);
    }

    [Fact]
    public void PeopleAreForgottenOnlyWhenKnown()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        Assert.Empty(processor.GetPeople());
        Assert.False(processor.ForgetPerson(3));
        processor.ForgetEveryone();
        Assert.False(processor.LoadPeople("missing.txt"));
    }

    [Fact]
    public void ADisposedProcessorIsRejected()
    {
        UFeelProcessor processor = TestEnvironment.ExternalProcessor();
        processor.Dispose();
        processor.Dispose();

        Assert.Throws<ObjectDisposedException>(() => processor.UpdateFrame());
        Assert.Throws<ArgumentException>(() => new UFeelProcessor(" ", null));
    }

    [Fact]
    public void MicrophonesAreSelectedByTheirId()
    {
        using UFeelProcessor withSpeech = TestEnvironment.ExternalProcessor(withSpeech: true);
        using UFeelProcessor withoutSpeech = TestEnvironment.ExternalProcessor();

        Assert.False(withSpeech.SelectMicrophone("no such microphone"));
        Assert.True(withSpeech.SelectMicrophone(null));
        Assert.Empty(withoutSpeech.GetMicrophones());
        Assert.False(withoutSpeech.HaveMicrophonesChanged());
    }

    [Fact]
    public void AVocabularyRejectsNullPhrases()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor(withSpeech: true);

        Assert.Throws<ArgumentNullException>(() => processor.SetSpeechVocabulary(null!));
        Assert.Throws<ArgumentException>(() => processor.SetSpeechVocabulary(new string[] { null! }));
        Assert.Throws<ArgumentException>(() => processor.SetSpeechVocabulary(new[] { "porte", null! }));
    }
}
