#nullable enable

using System.Diagnostics.CodeAnalysis;

namespace UFeel
{
    [SuppressMessage("Design", "CA1027", Justification = "Values mirror UFeelEmotionsStatus in ufeel.h.")]
    public enum EmotionStatus
    {
        InternalError = 0,
        InvalidProcessor = 1,
        UnsupportedFeature = 2,
        FrameUnavailable = 4,
        FaceUnavailable = 5,
        Calibrating = 6,
        Valid = 7,
        NoEmotion = 8,
    }
}
