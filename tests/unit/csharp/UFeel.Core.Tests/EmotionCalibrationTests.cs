namespace UFeel.Core.Tests;

public class EmotionCalibrationTests
{
    [Fact]
    public async Task WaitsForASteadyFaceThenStopsWhenCancelled()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.Start();
        RecordingPresenter presenter = new();
        using CancellationTokenSource cancellation = new();

        Task<EmotionCalibrationResult> calibration = new EmotionCalibration(session, presenter).RunAsync(cancellation.Token);
        Assert.True(TestEnvironment.Eventually(() => presenter.Emotions.Length >= 2, TimeSpan.FromSeconds(20)));
        cancellation.Cancel();
        EmotionCalibrationResult result = await calibration;

        Assert.Contains("Face detected. Get ready to act each emotion", presenter.Instructions);
        Assert.Equal(EmotionCalibration.Emotions[0], presenter.Emotions[1]);
        Assert.True(presenter.Hidden);
        Assert.True(result.Cancelled);
    }

    [Fact]
    public async Task ShowsEveryEmotionThenExplainsWhyAStillFaceFails()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.Start();
        RecordingPresenter presenter = new();
        EmotionCalibration calibration = new(session, presenter)
        {
            SteadyFaceDuration = TimeSpan.FromMilliseconds(100),
            EmotionDuration = TimeSpan.FromMilliseconds(300),
            MaxEmotionDuration = TimeSpan.FromMilliseconds(600),
        };

        EmotionCalibrationResult result = await calibration.RunAsync(CancellationToken.None).WaitAsync(TimeSpan.FromSeconds(40));

        Assert.Equal(EmotionCalibration.Emotions, presenter.Emotions.Skip(1));
        Assert.False(result.Succeeded);
        EmotionCalibrationDiagnostics diagnostics = Assert.IsType<EmotionCalibrationDiagnostics>(result.Diagnostics);
        Assert.NotEqual(EmotionCalibrationFailureReason.None, diagnostics.FailureReason);
        Assert.Equal(UFeelText.EmotionCalibrationFailure(diagnostics), result.Message);
        Assert.True(presenter.Hidden);
        Assert.False(calibration.IsRunning);
    }

    [Fact]
    public async Task RunsOnceAtATimeAndWaitsForAFace()
    {
        using UFeelSession session = new(TestEnvironment.HandVideoProcessor());
        session.Start();
        RecordingPresenter presenter = new();
        EmotionCalibration calibration = new(session, presenter);
        using CancellationTokenSource cancellation = new();

        Task<EmotionCalibrationResult> running = calibration.RunAsync(cancellation.Token);
        Assert.True(TestEnvironment.Eventually(() => presenter.Instructions.Length > 0));
        await Assert.ThrowsAsync<InvalidOperationException>(() => calibration.RunAsync(CancellationToken.None));
        await cancellation.CancelAsync();

        Assert.True((await running).Cancelled);
        Assert.Contains("Position your face in the camera view", presenter.Instructions);
    }

    [Fact]
    public void SuccessNamesTheHardestEmotionAndTheProfile()
    {
        EmotionCalibrationDiagnostics diagnostics = new();

        Assert.Equal("Emotions calibrated", EmotionCalibrationResult.Success(false, false, diagnostics, null).Message);
        Assert.Equal(
            "Emotions calibrated and profile saved",
            EmotionCalibrationResult.Success(true, true, diagnostics, null).Message);
        EmotionCalibrationResult result = EmotionCalibrationResult.Success(false, true, diagnostics, EmotionType.Sad);
        Assert.Equal(
            "Emotions calibrated, but the profile could not be saved. " + UFeelText.EmotionCalibrationHint(EmotionType.Sad),
            result.Message);
        Assert.Equal(EmotionType.Sad, result.HardestEmotion);
    }

    [Fact]
    public void RequiresASessionAndAPresenter()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());

        Assert.Throws<ArgumentNullException>(() => new EmotionCalibration(null!, new RecordingPresenter()));
        Assert.Throws<ArgumentNullException>(() => new EmotionCalibration(session, null!));
    }

    private sealed class RecordingPresenter : IEmotionCalibrationPresenter
    {
        private readonly object gate = new();
        private readonly List<EmotionType> emotions = new();
        private readonly List<string> instructions = new();

        public EmotionType[] Emotions
        {
            get
            {
                lock (gate)
                    return emotions.ToArray();
            }
        }

        public string[] Instructions
        {
            get
            {
                lock (gate)
                    return instructions.ToArray();
            }
        }

        public bool Hidden { get; private set; }

        public void Show()
        {
        }

        public void Hide() => Hidden = true;

        public void ShowEmotion(EmotionType emotion)
        {
            lock (gate)
                emotions.Add(emotion);
        }

        public void ShowProgress(float fraction)
        {
        }

        public void ShowInstruction(string text)
        {
            lock (gate)
                instructions.Add(text);
        }

        public void ShowStatus(string text)
        {
        }
    }
}
