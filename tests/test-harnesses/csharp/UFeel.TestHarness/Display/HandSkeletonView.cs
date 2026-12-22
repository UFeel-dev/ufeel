using System.Diagnostics.CodeAnalysis;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Media;
using UFeel;

namespace UFeelTest;

[SuppressMessage("Performance", "CA1812", Justification = "Created by MainWindow.axaml")]
internal sealed class HandSkeletonView : Control
{
    private static readonly IPen BonePen = new Pen(new SolidColorBrush(Color.Parse("#35D07F")), 3);
    private static readonly IBrush JointBrush = new SolidColorBrush(Color.Parse("#FFFFFF"));
    private static readonly IBrush PinchBrush = new SolidColorBrush(Color.Parse("#F2C94C"));

    private IReadOnlyList<Hand> hands = [];

    public void Show(IReadOnlyList<Hand> tracked)
    {
        hands = tracked;
        InvalidateVisual();
    }

    public override void Render(DrawingContext context)
    {
        double width = Bounds.Width;
        double height = Bounds.Height;
        foreach (Hand hand in hands)
        {
            Point At(int index)
            {
                return new Point(hand.Landmarks[index].X * width, hand.Landmarks[index].Y * height);
            }

            foreach ((int from, int to) in HandLandmark.Bones)
                context.DrawLine(BonePen, At(from), At(to));

            for (int index = 0; index < hand.Landmarks.Count; index++)
            {
                bool pinchTip = hand.IsPinching && index is HandLandmark.ThumbTip or HandLandmark.IndexTip;
                context.DrawEllipse(pinchTip ? PinchBrush : JointBrush, null, At(index), pinchTip ? 7 : 4, pinchTip ? 7 : 4);
            }
        }
    }
}
