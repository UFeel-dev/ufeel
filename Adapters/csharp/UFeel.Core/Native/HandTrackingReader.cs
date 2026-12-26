#nullable enable

using System;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class HandTrackingReader : IDisposable
    {
        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_hand_tracking_result,
            NativeMethods.ufeel_free_hand_tracking_result,
            "hand-tracking");

        public HandTrackingResult Read(IntPtr processor)
        {
            Marshal.StructureToPtr(NativeHandTrackingResult.Empty(), buffer.Pointer, false);

            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_hand_tracking_result(processor, buffer.Pointer);
            if (status == UFeelStatus.UnsupportedFeature)
                return HandTrackingResult.Unavailable(HandTrackingStatus.UnsupportedFeature);

            UFeelException.ThrowUnless(status, UFeelStatus.NoHandTracking, "retrieve the hands");

            NativeHandTrackingResult result = Marshal.PtrToStructure<NativeHandTrackingResult>(buffer.Pointer);

            if (!Enum.IsDefined(typeof(HandTrackingStatus), result.Status))
                throw new InvalidOperationException($"Unknown native hand-tracking status ({result.Status}).");

            int count = Math.Max(0, Math.Min(result.Count, result.Hands.Length));
            Hand[] hands = new Hand[count];
            for (int i = 0; i < count; i++)
                hands[i] = ToHand(result.Hands[i]);

            return new HandTrackingResult((HandTrackingStatus)result.Status, hands);
        }

        public void Dispose() => buffer.Dispose();

        private static Hand ToHand(NativeHand hand)
        {
            return new Hand(
                hand.Id,
                hand.Handedness == (int)Handedness.Left ? Handedness.Left : Handedness.Right,
                hand.HandednessScore,
                hand.Presence,
                new FaceBox(hand.Box.X, hand.Box.Y, hand.Box.Width, hand.Box.Height),
                ToPoints(hand.Landmarks),
                ToPoints(hand.WorldLandmarks),
                hand.PointerX,
                hand.PointerY,
                hand.VelocityX,
                hand.VelocityY,
                Enum.IsDefined(typeof(HandGesture), hand.Gesture) ? (HandGesture)hand.Gesture : HandGesture.None,
                hand.GestureScore,
                (HandFingers)hand.ExtendedFingers & HandFingers.All,
                (float[])hand.FingerCurl.Clone(),
                hand.PinchStrength,
                hand.IsPinching != 0,
                hand.PinchCount,
                Enum.IsDefined(typeof(HandSwipe), hand.LastSwipe) ? (HandSwipe)hand.LastSwipe : HandSwipe.None,
                hand.SwipeCount,
                (HandFeedback)hand.Feedback,
                hand.TrackedSeconds);
        }

        private static HandPoint[] ToPoints(NativePoint3[] points)
        {
            HandPoint[] converted = new HandPoint[points.Length];
            for (int i = 0; i < points.Length; i++)
                converted[i] = new HandPoint(points[i].X, points[i].Y, points[i].Z);

            return converted;
        }
    }
}
