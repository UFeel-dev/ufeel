using System.Globalization;
using System.Text;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private void ShowBodyTracking(BodyTrackingResult result)
    {
        BodySkeleton.Show(result.Body);
        BodyTrackingText.Text = result.Body is { } body ? DescribeBody(body) : UFeelText.BodyTracking(result);
    }

    private static string DescribeBody(Body body)
    {
        string placement = UFeelText.BodyPlacement(body.Feedback);
        return new StringBuilder()
            .AppendLine(CultureInfo.InvariantCulture, $"Presence  {body.Presence:F2}, tracked {body.TrackedSeconds:F1} s")
            .AppendLine(DescribeArm("Left", body.LeftArm))
            .AppendLine(DescribeArm("Right", body.RightArm))
            .AppendLine(CultureInfo.InvariantCulture, $"Shoulders {body.PositionX:F2}, {body.PositionY:F2} | lean {body.Lean:+0;-0;0} deg")
            .Append(placement.Length > 0 ? placement : "Well placed")
            .ToString();
    }

    private static string DescribeArm(string side, BodyArm arm)
    {
        return string.Format(
            CultureInfo.InvariantCulture,
            "{0,-5} arm {1:F0} deg, bend {2:F0} deg, visible {3:F2}",
            side,
            arm.Angle,
            arm.Bend,
            arm.Visibility);
    }
}
