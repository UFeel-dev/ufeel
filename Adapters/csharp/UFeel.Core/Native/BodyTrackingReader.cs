#nullable enable

using System;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class BodyTrackingReader : IDisposable
    {
        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_body_tracking_result,
            NativeMethods.ufeel_free_body_tracking_result,
            "body-tracking");

        public BodyTrackingResult Read(IntPtr processor)
        {
            Marshal.StructureToPtr(NativeBodyTrackingResult.Empty(), buffer.Pointer, false);

            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_body_tracking_result(processor, buffer.Pointer);
            if (status == UFeelStatus.UnsupportedFeature)
                return BodyTrackingResult.Unavailable(BodyTrackingStatus.UnsupportedFeature);

            UFeelException.ThrowUnless(status, UFeelStatus.NoBodyTracking, "retrieve the body");

            NativeBodyTrackingResult result = Marshal.PtrToStructure<NativeBodyTrackingResult>(buffer.Pointer);

            if (!Enum.IsDefined(typeof(BodyTrackingStatus), result.Status))
                throw new InvalidOperationException($"Unknown native body-tracking status ({result.Status}).");

            BodyTrackingStatus tracking = (BodyTrackingStatus)result.Status;
            return tracking == BodyTrackingStatus.Valid
                ? new BodyTrackingResult(tracking, ToBody(result.Body))
                : BodyTrackingResult.Unavailable(tracking);
        }

        public void Dispose() => buffer.Dispose();

        private static Body ToBody(NativeBody body)
        {
            return new Body(
                body.Presence,
                new FaceBox(body.Box.X, body.Box.Y, body.Box.Width, body.Box.Height),
                ToPoints(body.Landmarks),
                ToPoints(body.WorldLandmarks),
                body.PositionX,
                body.PositionY,
                body.Lean,
                ToArm(body.LeftArm),
                ToArm(body.RightArm),
                (BodyFeedback)body.Feedback,
                body.TrackedSeconds);
        }

        private static BodyArm ToArm(NativeBodyArm arm) => new(arm.Angle, arm.Bend, arm.Visibility);

        private static BodyPoint[] ToPoints(NativeBodyPoint[] points)
        {
            BodyPoint[] converted = new BodyPoint[points.Length];
            for (int i = 0; i < points.Length; i++)
                converted[i] = new BodyPoint(points[i].X, points[i].Y, points[i].Z, points[i].Visibility);

            return converted;
        }
    }
}
