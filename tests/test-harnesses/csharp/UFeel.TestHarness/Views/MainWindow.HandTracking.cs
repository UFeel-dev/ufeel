using System.Globalization;
using System.Text;
using Avalonia.Controls;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private const int HandTrackingTabIndex = 5;
    private static readonly string[] FingerNames = ["thumb", "index", "middle", "ring", "pinky"];

    private HandTrackingResult lastHandTracking = UFeelSnapshot.Initial.HandTracking;

    private void ShowHandTracking(HandTrackingResult result)
    {
        lastHandTracking = result;
        HandSkeleton.Show(result.Hands);
        HandTrackingText.Text = result.IsValid
            ? string.Join(Environment.NewLine + Environment.NewLine, result.Hands.Select(DescribeHand))
            : UFeelText.HandTracking(result);
        UpdateHandPointer();
    }

    private static string DescribeHand(Hand hand)
    {
        CultureInfo invariant = CultureInfo.InvariantCulture;
        StringBuilder text = new StringBuilder()
            .AppendLine(invariant, $"{hand.Handedness} hand #{hand.Id} ({hand.HandednessScore:F2}), tracked {hand.TrackedSeconds:F1} s")
            .AppendLine(invariant, $"Gesture   {hand.Gesture} {hand.GestureScore:F2}")
            .AppendLine(invariant, $"Pointer   {hand.PointerX:F2}, {hand.PointerY:F2} | speed {hand.VelocityX:+0.0;-0.0}, {hand.VelocityY:+0.0;-0.0}")
            .AppendLine(invariant, $"Pinch     {hand.PinchStrength:F2}{(hand.IsPinching ? " pinching" : string.Empty)} | {hand.PinchCount} pinches")
            .AppendLine(invariant, $"Swipe     {hand.LastSwipe} | {hand.SwipeCount} swipes");
        for (int finger = 0; finger < FingerNames.Length; finger++)
        {
            bool extended = hand.IsExtended((HandFingers)(1 << finger));
            text.AppendLine(invariant, $"{FingerNames[finger],-9} {hand.FingerCurl[finger]:F2}{(extended ? " extended" : string.Empty)}");
        }

        string placement = UFeelText.HandPlacement(hand.Feedback);
        text.Append(placement.Length > 0 ? placement : "Well placed");
        return text.ToString();
    }

    private void UpdateHandPointer()
    {
        Hand? hand = lastHandTracking.Primary;
        HandPointerOverlay.IsVisible = hand is not null && Tabs.SelectedIndex == HandTrackingTabIndex;
        if (hand is null || !HandPointerOverlay.IsVisible)
            return;

        HandPointerMarker.Opacity = hand.IsPinching ? 1 : 0.5;
        PlaceMarker(HandPointerCanvas, HandPointerMarker, hand.PointerX, hand.PointerY);
    }

    private async void MaxHandsButton_OnChecked(object? sender, RoutedEventArgs e)
    {
        if (sender is not RadioButton { IsChecked: true } || session is null)
            return;

        int count = sender == OneHandButton ? 1 : 2;
        try
        {
            await session.ExecuteAsync(processor => processor.SetHandTrackingMaxHands(count));
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }
}
