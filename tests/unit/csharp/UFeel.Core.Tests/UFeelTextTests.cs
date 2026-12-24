namespace UFeel.Core.Tests;

public class UFeelTextTests
{
    private static readonly Dictionary<string, float> TwoScores = new() { ["sad"] = 0.25F, ["happy"] = 0.7F };

    [Theory]
    [InlineData(EmotionStatus.FaceUnavailable, "Face not detected")]
    [InlineData(EmotionStatus.NoEmotion, "Face detected, no clear emotion")]
    [InlineData(EmotionStatus.FrameUnavailable, "Camera frame unavailable")]
    [InlineData(EmotionStatus.UnsupportedFeature, "Emotion detection is not built in")]
    [InlineData(EmotionStatus.Calibrating, "Emotion calibration in progress")]
    [InlineData(EmotionStatus.InternalError, "Emotion data unavailable")]
    [InlineData(EmotionStatus.Valid, "No data")]
    public void EmotionsWithoutScoresGiveTheReason(EmotionStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.Emotions(EmotionResult.Unavailable(status)));
    }

    [Fact]
    public void EmotionsAreListedFromTheStrongest()
    {
        EmotionResult result = new(EmotionStatus.Valid, TwoScores);

        Assert.Equal(Lines("happy: 0.700", "sad: 0.250"), UFeelText.Emotions(result));
        Assert.Equal("Happy", UFeelText.DominantEmotion(result));
        Assert.Equal("None", UFeelText.DominantEmotion(EmotionResult.Unavailable(EmotionStatus.NoEmotion)));
    }

    [Fact]
    public void AffectShowsValenceAndArousal()
    {
        EmotionResult result = new(EmotionStatus.Valid, TwoScores, affect: new Affect(0.5F, -0.25F, AffectSource.Model));

        Assert.Equal(Lines("Valence: 0.50", "Arousal: -0.25"), UFeelText.Affect(result));
        Assert.Equal("Valence and arousal unavailable", UFeelText.Affect(EmotionResult.Unavailable(EmotionStatus.NoEmotion)));
    }

    [Theory]
    [InlineData(SpeechToTextStatus.Disabled, "Speech recognition is disabled")]
    [InlineData(SpeechToTextStatus.NoSpeech, "No speech detected")]
    [InlineData(SpeechToTextStatus.Valid, "open the door")]
    [InlineData(SpeechToTextStatus.UnsupportedFeature, "Speech recognition is not built in")]
    [InlineData(SpeechToTextStatus.InternalError, "Speech result unavailable")]
    public void SpeechGivesTheTextOrTheReason(SpeechToTextStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.SpeechToText(new SpeechToTextResult(status, "open the door")));
    }

    [Fact]
    public void TheDefaultMicrophoneIsNamedWhenKnown()
    {
        MicrophoneDevice headset = new("1", "Headset", isDefault: false);
        MicrophoneDevice webcam = new("2", "Webcam", isDefault: true);

        Assert.Equal("Default microphone (Webcam)", UFeelText.DefaultMicrophone(new[] { headset, webcam }));
        Assert.Equal("Default microphone", UFeelText.DefaultMicrophone(new[] { headset }));
        Assert.Throws<ArgumentNullException>(() => UFeelText.DefaultMicrophone(null!));
    }

    [Theory]
    [InlineData(EyeTrackingStatus.FaceUnavailable, "Face not detected")]
    [InlineData(EyeTrackingStatus.LowQuality, "Eye landmarks are low quality")]
    [InlineData(EyeTrackingStatus.Disabled, "Eye tracking is disabled")]
    [InlineData(EyeTrackingStatus.FrameUnavailable, "Camera frame unavailable")]
    [InlineData(EyeTrackingStatus.UnsupportedFeature, "Eye tracking is not built in")]
    [InlineData(EyeTrackingStatus.InternalError, "Eye tracking unavailable")]
    public void UntrackedEyesGiveTheReason(EyeTrackingStatus status, string expected)
    {
        EyeTrackingResult result = EyeTrackingResult.Unavailable(status);

        Assert.Equal(expected, UFeelText.Directions(result));
        Assert.Empty(UFeelText.Eyes(result));
        Assert.Equal("Screen position unavailable", UFeelText.EyeTracking(result));
    }

    [Theory]
    [InlineData(EyeTrackingDirection.None, "No direction")]
    [InlineData(EyeTrackingDirection.Center, "center")]
    [InlineData(EyeTrackingDirection.Left | EyeTrackingDirection.Up, "left, up")]
    [InlineData(EyeTrackingDirection.Right | EyeTrackingDirection.Down, "right, down")]
    public void TrackedEyesGiveTheirDirections(EyeTrackingDirection directions, string expected)
    {
        Assert.Equal(expected, UFeelText.Directions(Eyes(directions, EyeState.Tracked)));
    }

    [Fact]
    public void ClosedEyesHaveNoDirection()
    {
        const EyeState closed = EyeState.Tracked | EyeState.LeftClosed | EyeState.RightClosed;

        Assert.Equal("Eyes closed", UFeelText.Directions(Eyes(EyeTrackingDirection.Down, closed)));
        Assert.Equal("down", UFeelText.Directions(Eyes(EyeTrackingDirection.Down, EyeState.Tracked | EyeState.LeftClosed)));
    }

    [Fact]
    public void TrackedEyesGiveTheirMeasures()
    {
        EyeTrackingResult result = Eyes(EyeTrackingDirection.Center, EyeState.Tracked);

        Assert.Equal(Lines("Gaze: (+0.10, -0.20)", "Openness: L 0.30 R 0.40", "Blinks: 5"), UFeelText.Eyes(result));
        Assert.StartsWith(
            Lines("Recorded: (0.300, 0.400)", "Estimated: (0.100, 0.200)", "Confidence: 90"),
            UFeelText.EyeTracking(result),
            StringComparison.Ordinal);
    }

    [Theory]
    [InlineData(HeartRateStatus.Valid, "72")]
    [InlineData(HeartRateStatus.JsonParseError, "JSON parse error")]
    [InlineData(HeartRateStatus.WrongPairingCode, "Wrong pairing code")]
    [InlineData(HeartRateStatus.JsonParseOutOfRange, "JSON parse - out of range")]
    [InlineData(HeartRateStatus.RequestFailed, "Request failed")]
    [InlineData(HeartRateStatus.NoData, "No data")]
    [InlineData(HeartRateStatus.UnsupportedFeature, "Heart rate is not built in")]
    [InlineData(HeartRateStatus.InternalError, "Heart rate unavailable")]
    public void HeartRateGivesTheBeatsOrTheReason(HeartRateStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.HeartRate(new HeartRateResult(status, 72)));
    }

    [Theory]
    [InlineData(HandTrackingStatus.HandUnavailable, "No hand")]
    [InlineData(HandTrackingStatus.FrameUnavailable, "Camera frame unavailable")]
    [InlineData(HandTrackingStatus.UnsupportedFeature, "Hand tracking is not built in")]
    [InlineData(HandTrackingStatus.InternalError, "Hand tracking unavailable")]
    public void MissingHandsGiveTheReason(HandTrackingStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.HandTracking(HandTrackingResult.Unavailable(status)));
    }

    [Fact]
    public void EachHandHasItsLine()
    {
        HandTrackingResult result = new(HandTrackingStatus.Valid, new[]
        {
            TestResults.Hand(1, Handedness.Left, HandGesture.Fist, isPinching: true, HandFeedback.TooFar),
            TestResults.Hand(2, Handedness.Right, HandGesture.OpenPalm),
        });

        Assert.Equal(
            Lines("Left hand: Fist, pinching, pointer (0.25, 0.75), Come closer", "Right hand: OpenPalm, pointer (0.25, 0.75)"),
            UFeelText.HandTracking(result));
    }

    [Theory]
    [InlineData(HandFeedback.None, "")]
    [InlineData(HandFeedback.TooClose | HandFeedback.TopEdge, "Move back")]
    [InlineData(HandFeedback.TooFar, "Come closer")]
    [InlineData(HandFeedback.LeftEdge, "Move right")]
    [InlineData(HandFeedback.RightEdge, "Move left")]
    [InlineData(HandFeedback.TopEdge, "Move down")]
    [InlineData(HandFeedback.BottomEdge, "Raise your hand")]
    public void HandPlacementTellsHowToMove(HandFeedback feedback, string expected)
    {
        Assert.Equal(expected, UFeelText.HandPlacement(feedback));
    }

    [Theory]
    [InlineData(BodyTrackingStatus.BodyUnavailable, "No body")]
    [InlineData(BodyTrackingStatus.FrameUnavailable, "Camera frame unavailable")]
    [InlineData(BodyTrackingStatus.UnsupportedFeature, "Body tracking is not built in")]
    [InlineData(BodyTrackingStatus.InternalError, "Body tracking unavailable")]
    public void AMissingBodyGivesTheReason(BodyTrackingStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.BodyTracking(BodyTrackingResult.Unavailable(status)));
    }

    [Fact]
    public void ABodyShowsItsArmsAndLean()
    {
        BodyTrackingResult result = new(BodyTrackingStatus.Valid, TestResults.Body(BodyFeedback.LeftEdge));

        Assert.Equal("Left arm 90 deg, right arm 10 deg, lean -5 deg, Move right", UFeelText.BodyTracking(result));
    }

    [Theory]
    [InlineData(BodyFeedback.None, "")]
    [InlineData(BodyFeedback.TooClose, "Step back")]
    [InlineData(BodyFeedback.TopEdge, "Step back")]
    [InlineData(BodyFeedback.BottomEdge, "Step back")]
    [InlineData(BodyFeedback.TooFar, "Come closer")]
    [InlineData(BodyFeedback.LeftEdge, "Move right")]
    [InlineData(BodyFeedback.RightEdge, "Move left")]
    public void BodyPlacementTellsHowToMove(BodyFeedback feedback, string expected)
    {
        Assert.Equal(expected, UFeelText.BodyPlacement(feedback));
    }

    [Theory]
    [InlineData(FaceRecognitionStatus.Valid, "Person 3, similarity 0.75")]
    [InlineData(FaceRecognitionStatus.Remembering, "Remembering, 40%")]
    [InlineData(FaceRecognitionStatus.Checking, "Checking the face")]
    [InlineData(FaceRecognitionStatus.Unknown, "Nobody remembered")]
    [InlineData(FaceRecognitionStatus.FaceUnavailable, "No face")]
    [InlineData(FaceRecognitionStatus.FrameUnavailable, "Camera frame unavailable")]
    [InlineData(FaceRecognitionStatus.UnsupportedFeature, "Face recognition is not built in")]
    [InlineData(FaceRecognitionStatus.InternalError, "Face recognition unavailable")]
    public void FaceRecognitionGivesThePersonOrTheReason(FaceRecognitionStatus status, string expected)
    {
        Assert.Equal(expected, UFeelText.FaceRecognition(new FaceRecognitionResult(status, 3, 0.75F, 0.4F, default)));
    }

    [Fact]
    public void MissingResultsAreRejected()
    {
        Assert.Throws<ArgumentNullException>(() => UFeelText.HandTracking(null!));
        Assert.Throws<ArgumentNullException>(() => UFeelText.BodyTracking(null!));
        Assert.Throws<ArgumentNullException>(() => UFeelText.FaceRecognition(null!));
        Assert.Throws<ArgumentNullException>(() => UFeelText.EyeTrackingCalibrationFailure(null!));
        Assert.Throws<ArgumentNullException>(() => UFeelText.EmotionCalibrationFailure(null!));
    }

    [Fact]
    public void AnEyeTrackingFailureListsOnlyWhatWentWrong()
    {
        EyeTrackingCalibrationDiagnostics diagnostics = new()
        {
            FailureReason = EyeTrackingCalibrationFailureReason.InsufficientSamples,
            InputTargetCount = 9,
        };

        Assert.Equal(
            Lines(
                "Failure: There were not enough usable samples. Keep your head steady and look directly at each target.",
                "Valid targets: 0/9",
                "Targets with enough raw samples: 0",
                "Targets with enough retained samples: 0",
                "Horizontal span: 0.000, vertical span: 0.000"),
            UFeelText.EyeTrackingCalibrationFailure(diagnostics));
    }

    [Fact]
    public void AnEyeTrackingFailureListsEveryMeasureItHas()
    {
        string text = UFeelText.EyeTrackingCalibrationFailure(new EyeTrackingCalibrationDiagnostics
        {
            InvalidTargetCount = 1,
            TargetsWithInsufficientRawSamples = 2,
            TargetsWithInsufficientRetainedSamples = 3,
            MinimumRetainedSamples = 4,
            MaximumRetainedSamples = 40,
            CrossValidationTargetsEvaluated = 5,
            MeanCrossValidationError = 0.125F,
            MaximumCrossValidationError = 0.5F,
            RegressionFailures = 6,
            MeanErrorExceeded = true,
            MaximumErrorExceeded = true,
        });

        Assert.Contains("Invalid targets: 1", text, StringComparison.Ordinal);
        Assert.Contains("Targets with insufficient raw samples: 2", text, StringComparison.Ordinal);
        Assert.Contains("Targets with insufficient retained samples: 3", text, StringComparison.Ordinal);
        Assert.Contains("Retained samples per target: 4-40", text, StringComparison.Ordinal);
        Assert.Contains("Cross-validation targets evaluated: 5", text, StringComparison.Ordinal);
        Assert.Contains("Mean cross-validation error: 0.125", text, StringComparison.Ordinal);
        Assert.Contains("Maximum cross-validation error: 0.500", text, StringComparison.Ordinal);
        Assert.Contains("Regression failures: 6", text, StringComparison.Ordinal);
        Assert.Contains("The mean-error threshold was exceeded.", text, StringComparison.Ordinal);
        Assert.Contains("The maximum-error threshold was exceeded.", text, StringComparison.Ordinal);
    }

    [Fact]
    public void AnEmotionFailureListsItsSamples()
    {
        EmotionCalibrationDiagnostics diagnostics = new()
        {
            FailureReason = EmotionCalibrationFailureReason.IndistinctExpressions,
            TargetCount = 7,
            TargetsWithEnoughSamples = 6,
            MinimumSamples = 3,
            MaximumSamples = 30,
            MeanAccuracy = 0.4F,
        };

        Assert.Equal(
            Lines(
                "Failure: The expressions were too similar to tell apart. Repeat emotion calibration with clearer expressions.",
                "Emotions with enough samples: 6/7",
                "Samples per emotion: 3-30",
                "Mean accuracy: 0.40"),
            UFeelText.EmotionCalibrationFailure(diagnostics));
        Assert.DoesNotContain(
            "Samples per emotion",
            UFeelText.EmotionCalibrationFailure(new EmotionCalibrationDiagnostics()),
            StringComparison.Ordinal);
    }

    [Fact]
    public void EveryReasonAndEmotionHasItsOwnText()
    {
        AssertDistinct(Enum.GetValues<EyeTrackingCalibrationFailureReason>().Select(UFeelText.EyeTrackingCalibrationFailure));
        AssertDistinct(Enum.GetValues<EmotionCalibrationFailureReason>().Select(UFeelText.EmotionCalibrationFailure));
        AssertDistinct(Enum.GetValues<EmotionType>().Select(UFeelText.EmotionCalibrationTip));
    }

    private static void AssertDistinct(IEnumerable<string> texts)
    {
        string[] all = texts.ToArray();
        Assert.Equal(all.Length, all.Distinct().Count());
    }

    private static string Lines(params string[] lines) => string.Join(Environment.NewLine, lines);

    private static EyeTrackingResult Eyes(EyeTrackingDirection directions, EyeState state)
    {
        return new EyeTrackingResult(
            EyeTrackingStatus.Valid, 0.1F, 0.2F, 0.3F, 0.4F, 0.9F, directions, 0.1F, -0.2F, 0.3F, 0.4F, state, 5);
    }
}
