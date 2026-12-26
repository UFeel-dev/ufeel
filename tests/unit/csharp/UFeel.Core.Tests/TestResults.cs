namespace UFeel.Core.Tests;

internal static class TestResults
{
    public static Hand Hand(
        int id,
        Handedness handedness,
        HandGesture gesture = HandGesture.None,
        bool isPinching = false,
        HandFeedback feedback = HandFeedback.None,
        HandFingers extended = HandFingers.None)
    {
        return new Hand(
            id, handedness, 1F, 1F, default, Array.Empty<HandPoint>(), Array.Empty<HandPoint>(), 0.25F, 0.75F, 0F, 0F,
            gesture, 1F, extended, Array.Empty<float>(), 0F, isPinching, 0, HandSwipe.None, 0, feedback, 1F);
    }

    public static Body Body(BodyFeedback feedback = BodyFeedback.None)
    {
        return new Body(
            1F, default, Array.Empty<BodyPoint>(), Array.Empty<BodyPoint>(), 0.5F, 0.5F, -5F,
            new BodyArm(90F, 0F, 1F), new BodyArm(10F, 0F, 1F), feedback, 1F);
    }
}
