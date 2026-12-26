namespace UFeel.Core.Tests;

public class EyeTrackingCalibrationTests
{
    [Fact]
    public async Task ShowsEveryTargetThenExplainsWhyAStillFaceFails()
    {
        using UFeelSession session = new(TestEnvironment.FaceVideoProcessor());
        session.Start();
        RecordingPresenter presenter = new();
        EyeTrackingCalibration calibration = new(session, presenter)
        {
            SteadyFaceDuration = TimeSpan.FromMilliseconds(100),
            MaxTargetDuration = TimeSpan.FromMilliseconds(300),
        };

        EyeTrackingCalibrationResult result = await calibration.RunAsync(CancellationToken.None).WaitAsync(TimeSpan.FromSeconds(40));

        Assert.Equal(EyeTrackingCalibration.Targets, presenter.Targets.Distinct());
        Assert.Contains("Face detected. Keep your face steady and eyes open", presenter.Instructions);
        Assert.False(result.Succeeded);
        Assert.False(result.Cancelled);
        EyeTrackingCalibrationDiagnostics diagnostics = Assert.IsType<EyeTrackingCalibrationDiagnostics>(result.Diagnostics);
        Assert.NotEqual(EyeTrackingCalibrationFailureReason.None, diagnostics.FailureReason);
        Assert.Equal(UFeelText.EyeTrackingCalibrationFailure(diagnostics), result.Message);
        AssertStopped(session, calibration, presenter);
    }

    [Fact]
    public async Task WaitsForAFaceUntilItIsCancelled()
    {
        using UFeelSession session = new(TestEnvironment.HandVideoProcessor());
        session.Start();
        RecordingPresenter presenter = new();
        EyeTrackingCalibration calibration = new(session, presenter);
        using CancellationTokenSource cancellation = new();

        Task<EyeTrackingCalibrationResult> running = calibration.RunAsync(cancellation.Token);
        Assert.True(TestEnvironment.Eventually(() => presenter.Instructions.Length > 0));
        await Assert.ThrowsAsync<InvalidOperationException>(() => calibration.RunAsync(CancellationToken.None));
        await cancellation.CancelAsync();
        EyeTrackingCalibrationResult result = await running;

        Assert.True(result.Cancelled);
        Assert.Contains("Position your face in the camera view and keep your eyes open", presenter.Instructions);
        Assert.Single(presenter.Targets);
        AssertStopped(session, calibration, presenter);
    }

    [Fact]
    public void SuccessTellsWhetherTheProfileWasSaved()
    {
        Assert.Equal("Eye tracking calibrated", EyeTrackingCalibrationResult.Success(false, hasProfileStore: false).Message);
        Assert.Equal(
            "Eye tracking calibrated and profile saved",
            EyeTrackingCalibrationResult.Success(true, hasProfileStore: true).Message);
        EyeTrackingCalibrationResult unsaved = EyeTrackingCalibrationResult.Success(false, hasProfileStore: true);
        Assert.Equal("Eye tracking calibrated, but the profile could not be saved", unsaved.Message);
        Assert.True(unsaved.Succeeded);
        Assert.False(unsaved.ProfileSaved);
    }

    [Fact]
    public void RequiresASessionAndAPresenter()
    {
        using UFeelSession session = new(TestEnvironment.ExternalProcessor());

        Assert.Throws<ArgumentNullException>(() => new EyeTrackingCalibration(null!, new RecordingPresenter()));
        Assert.Throws<ArgumentNullException>(() => new EyeTrackingCalibration(session, null!));
    }

    private static void AssertStopped(UFeelSession session, EyeTrackingCalibration calibration, RecordingPresenter presenter)
    {
        Assert.True(presenter.Hidden);
        Assert.False(calibration.IsRunning);
        Assert.False(session.Demand.Active(Clock.Now).Includes(DetectionType.EyeTracking));
    }

    private sealed class RecordingPresenter : IEyeTrackingCalibrationPresenter
    {
        private readonly object gate = new();
        private readonly List<(float X, float Y)> targets = new();
        private readonly List<string> instructions = new();

        public (float X, float Y)[] Targets
        {
            get
            {
                lock (gate)
                    return targets.ToArray();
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

        public void ShowTarget(float x, float y)
        {
            lock (gate)
                targets.Add((x, y));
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
