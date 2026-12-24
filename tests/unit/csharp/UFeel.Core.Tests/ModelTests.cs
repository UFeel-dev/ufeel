namespace UFeel.Core.Tests;

public class ModelTests
{
    [Theory]
    [InlineData("happy", EmotionType.Happy)]
    [InlineData("Surprised", EmotionType.Surprised)]
    [InlineData("contempt", EmotionType.None)]
    [InlineData("4", EmotionType.None)]
    [InlineData("", EmotionType.None)]
    public void EmotionLabelsAreParsed(string label, EmotionType expected)
    {
        Assert.Equal(expected, EmotionResult.Parse(label));
    }

    [Fact]
    public void TheDominantEmotionIgnoresUnknownLabels()
    {
        EmotionResult result = new(
            EmotionStatus.Valid,
            new Dictionary<string, float> { ["contempt"] = 0.9F, ["sad"] = 0.3F, ["happy"] = 0.2F });

        Assert.Equal(EmotionType.Sad, result.Dominant);
        Assert.Empty(result.Probabilities);
        Assert.Empty(default(EmotionResult).Scores);
        Assert.Null(default(EmotionResult).Dominant);
    }

    [Fact]
    public void HandsAreFoundByIdAndSide()
    {
        Hand left = TestResults.Hand(4, Handedness.Left, extended: HandFingers.Index | HandFingers.Middle);
        HandTrackingResult result = new(HandTrackingStatus.Valid, new[] { left });

        Assert.Same(left, result.Find(4));
        Assert.Null(result.Find(5));
        Assert.Same(left, result.Find(Handedness.Left));
        Assert.Null(result.Find(Handedness.Right));
        Assert.True(left.IsExtended(HandFingers.Index | HandFingers.Middle));
        Assert.False(left.IsExtended(HandFingers.Index | HandFingers.Thumb));
        Assert.False(new HandTrackingResult(HandTrackingStatus.Valid, Array.Empty<Hand>()).IsValid);
    }

    [Fact]
    public void BonesLinkExistingLandmarks()
    {
        Assert.All(HandLandmark.Bones, bone => Assert.True(bone.From < HandLandmark.Count && bone.To < HandLandmark.Count));
        Assert.All(BodyLandmark.Bones, bone => Assert.True(bone.From < BodyLandmark.Count && bone.To < BodyLandmark.Count));
    }

    [Fact]
    public void SpeechOutsideTheVocabularyIsUnknown()
    {
        Assert.True(new SpeechWord(SpeechWord.UnknownText, 1F, 0F, 1F).IsUnknown);
        Assert.False(new SpeechWord("door", 1F, 0F, 1F).IsUnknown);
        Assert.Throws<ArgumentNullException>(() => new SpeechWord(null!, 1F, 0F, 1F));
    }

    [Fact]
    public void AnUtteranceKeepsItsWords()
    {
        SpeechWord[] words = { new("open", 0.5F, 0F, 0.5F) };
        SpeechUtterance utterance = new(3, isFinal: true, "open", words, 0.4F, 0.2F, 1500);

        Assert.Same(words, utterance.Words);
        Assert.Throws<ArgumentNullException>(() => new SpeechUtterance(3, true, null!, words, 0F, 0F, 0));
        Assert.Throws<ArgumentNullException>(() => new SpeechUtterance(3, true, "open", null!, 0F, 0F, 0));
    }

    [Fact]
    public void DevicesNeedAnIdAndAName()
    {
        Assert.Throws<ArgumentNullException>(() => new MicrophoneDevice(null!, "Webcam", true));
        Assert.Throws<ArgumentNullException>(() => new MicrophoneDevice("1", null!, true));
        Assert.Throws<ArgumentNullException>(() => new CameraDevice(null!, "Webcam", false));
        Assert.Throws<ArgumentNullException>(() => new CameraDevice("1", null!, false));
    }

    [Fact]
    public void OnlyASingleFeatureHasAnIndex()
    {
        for (int i = 0; i < DetectionTypes.Each.Length; i++)
            Assert.Equal(i, DetectionTypes.IndexOf(DetectionTypes.Each[i]));

        Assert.Throws<ArgumentOutOfRangeException>(() => DetectionTypes.IndexOf(DetectionTypes.Motion));
    }

    [Fact]
    public void ExceptionsNameTheOperationAndTheStatus()
    {
        string[] messages = Enum.GetValues<UFeelStatus>()
            .Where(status => status != UFeelStatus.Ok)
            .Select(status => new UFeelException(status, "test").Message)
            .ToArray();

        Assert.All(messages, message => Assert.StartsWith("Failed to test: ", message, StringComparison.Ordinal));
        Assert.DoesNotContain(messages, message => message.Contains("unknown", StringComparison.OrdinalIgnoreCase));
        Assert.Contains("unknown", new UFeelException((UFeelStatus)999, "test").Message, StringComparison.OrdinalIgnoreCase);
        Assert.Equal(UFeelStatus.InternalError, new UFeelException().Status);
        Assert.Equal(UFeelStatus.InternalError, new UFeelException("lost").Status);
        Assert.IsType<IOException>(new UFeelException("lost", new IOException()).InnerException);
    }
}
