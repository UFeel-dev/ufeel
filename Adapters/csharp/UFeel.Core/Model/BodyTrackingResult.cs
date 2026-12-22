#nullable enable

namespace UFeel
{
    public sealed class BodyTrackingResult
    {
        public BodyTrackingResult(BodyTrackingStatus status, Body? body)
        {
            Status = status;
            Body = body;
        }

        public BodyTrackingStatus Status { get; }

        /// <summary>Gets the largest body of the frame, null without a body.</summary>
        public Body? Body { get; }

        public bool IsValid => Status == BodyTrackingStatus.Valid && Body != null;

        public static BodyTrackingResult Unavailable(BodyTrackingStatus status) => new(status, null);
    }
}
