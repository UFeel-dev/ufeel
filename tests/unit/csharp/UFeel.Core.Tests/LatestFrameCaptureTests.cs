namespace UFeel.Core.Tests;

public class LatestFrameCaptureTests
{
    [Fact]
    public void CapturesFramesFromAVideoSource()
    {
        using UFeelProcessor processor = TestEnvironment.FaceVideoProcessor();
        LatestFrameCapture capture = new();

        for (int i = 0; i < 3; i++)
            Assert.Equal(UFeelStatus.Ok, capture.Capture(processor));

        Assert.True(processor.TryGetFrameSize(out int width, out int height));
        Assert.Equal((512, 512), (width, height));
    }

    [Fact]
    public void ReportsAnInvalidFrameWithoutFrames()
    {
        using UFeelProcessor processor = TestEnvironment.ExternalProcessor();

        Assert.Equal(UFeelStatus.InvalidFrame, new LatestFrameCapture().Capture(processor));
    }
}
