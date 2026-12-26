using System.Diagnostics.CodeAnalysis;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using UFeel;

namespace UFeelTest;

[SuppressMessage("Performance", "CA1812", Justification = "Created by MainWindow.axaml")]
internal sealed class BodySkeletonView : Control
{
    private const float Visible = 0.5F;
    private static readonly IPen BonePen = new Pen(new SolidColorBrush(Color.Parse("#35D07F")), 4);
    private static readonly IBrush JointBrush = new SolidColorBrush(Color.Parse("#FFFFFF"));

    private Body? body;

    public void Show(Body? tracked)
    {
        body = tracked;
        InvalidateVisual();
    }

    public override void Render(DrawingContext context)
    {
        if (body is null)
            return;

        IReadOnlyList<BodyPoint> points = body.Landmarks;
        Point At(int index)
        {
            return new(points[index].X * Bounds.Width, points[index].Y * Bounds.Height);
        }

        foreach ((int from, int to) in BodyLandmark.Bones)
        {
            if (points[from].Visibility >= Visible && points[to].Visibility >= Visible)
                context.DrawLine(BonePen, At(from), At(to));
        }

        for (int index = BodyLandmark.LeftShoulder; index < points.Count; index++)
        {
            if (points[index].Visibility >= Visible)
                context.DrawEllipse(JointBrush, null, At(index), 5, 5);
        }
    }
}
