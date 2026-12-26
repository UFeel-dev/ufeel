#nullable enable

using System.Diagnostics.CodeAnalysis;

namespace UFeel
{
    [SuppressMessage("Design", "CA1027", Justification = "Values mirror UFeelFaceRecognitionStatus in ufeel.h.")]
    public enum FaceRecognitionStatus
    {
        InternalError = 0,
        InvalidProcessor = 1,
        UnsupportedFeature = 2,
        FrameUnavailable = 4,
        FaceUnavailable = 5,
        Remembering = 6,

        /// <summary>A remembered person is recognized.</summary>
        Valid = 7,

        /// <summary>The face belongs to nobody remembered.</summary>
        Unknown = 8,

        /// <summary>It is too early to tell who this is.</summary>
        Checking = 9,
    }
}
