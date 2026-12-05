#nullable enable

namespace UFeel
{
    public enum EyeTrackingStatus
    {
        InternalError = 0,
        InvalidProcessor = 1,
        UnsupportedFeature = 2,
        Disabled = 3,
        FrameUnavailable = 4,
        FaceUnavailable = 5,
        Calibrating = 6,
        Valid = 7,
        NotCalibrated = 8,
        LowQuality = 9,
    }
}
