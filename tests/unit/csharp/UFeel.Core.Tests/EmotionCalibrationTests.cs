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
