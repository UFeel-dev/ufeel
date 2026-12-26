#nullable enable

using System.Diagnostics.CodeAnalysis;

namespace UFeel
{
    [SuppressMessage("Design", "CA1027", Justification = "Values mirror UFeelHandTrackingStatus in ufeel.h.")]
    public enum HandTrackingStatus
    {
        InternalError = 0,
        InvalidProcessor = 1,
        UnsupportedFeature = 2,
        FrameUnavailable = 4,
        HandUnavailable = 5,
        Valid = 7,
    }
}
