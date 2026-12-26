#nullable enable

using System.Diagnostics.CodeAnalysis;

namespace UFeel
{
    [SuppressMessage("Design", "CA1027", Justification = "Values mirror UFeelBodyTrackingStatus in ufeel.h.")]
    public enum BodyTrackingStatus
    {
        InternalError = 0,
        InvalidProcessor = 1,
        UnsupportedFeature = 2,
        FrameUnavailable = 4,
        BodyUnavailable = 5,
        Valid = 7,
    }
}
