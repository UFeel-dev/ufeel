#nullable enable

namespace UFeel
{
    public sealed class UFeelSnapshot
    {
        public static readonly UFeelSnapshot Initial = new(
            sequence: 0,
            frameAvailable: false,
            message: null,
            emotions: EmotionResult.Unavailable(EmotionStatus.FrameUnavailable),
            eyeTracking: EyeTrackingResult.Unavailable(EyeTrackingStatus.FrameUnavailable),
            speechToText: SpeechToTextResult.Unavailable(SpeechToTextStatus.Disabled),
            heartRate: HeartRateResult.Unavailable(HeartRateStatus.NoData));

        public UFeelSnapshot(
            long sequence,
            bool frameAvailable,
            string? message,
            EmotionResult emotions,
            EyeTrackingResult eyeTracking,
            SpeechToTextResult speechToText,
            HeartRateResult heartRate,
            UFeelStatus frameStatus = UFeelStatus.InvalidFrame,
            FeatureTiming emotionsTiming = default,
            FeatureTiming eyeTrackingTiming = default,
            FeatureTiming speechToTextTiming = default,
            FeatureTiming heartRateTiming = default)
        {
            Sequence = sequence;
            FrameAvailable = frameAvailable;
            Message = message;
            Emotions = emotions;
            EyeTracking = eyeTracking;
            SpeechToText = speechToText;
            HeartRate = heartRate;
            FrameStatus = frameStatus;
            EmotionsTiming = emotionsTiming;
            EyeTrackingTiming = eyeTrackingTiming;
            SpeechToTextTiming = speechToTextTiming;
            HeartRateTiming = heartRateTiming;
        }

        public long Sequence { get; }

        public bool FrameAvailable { get; }

        /// <summary>Gets <see cref="UFeelStatus.Ok"/>, <see cref="UFeelStatus.InvalidFrame"/> or <see cref="UFeelStatus.CameraUnavailable"/>.</summary>
        public UFeelStatus FrameStatus { get; }

        /// <summary>Gets the status message, null when the last step succeeded.</summary>
        public string? Message { get; }

        public EmotionResult Emotions { get; }

        /// <summary>Gets the smoothed eye tracking estimate.</summary>
        public EyeTrackingResult EyeTracking { get; }

        public SpeechToTextResult SpeechToText { get; }
        public HeartRateResult HeartRate { get; }

        public FeatureTiming EmotionsTiming { get; }
        public FeatureTiming EyeTrackingTiming { get; }
        public FeatureTiming SpeechToTextTiming { get; }
        public FeatureTiming HeartRateTiming { get; }
    }
}
