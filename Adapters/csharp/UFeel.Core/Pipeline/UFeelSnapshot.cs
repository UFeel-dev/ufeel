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
            heartRate: HeartRateResult.Unavailable(HeartRateStatus.NoData),
            handTracking: HandTrackingResult.Unavailable(HandTrackingStatus.FrameUnavailable),
            bodyTracking: BodyTrackingResult.Unavailable(BodyTrackingStatus.FrameUnavailable),
            faceRecognition: FaceRecognitionResult.Unavailable(FaceRecognitionStatus.FrameUnavailable));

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
            FeatureTiming heartRateTiming = default,
            HandTrackingResult? handTracking = null,
            FeatureTiming handTrackingTiming = default,
            BodyTrackingResult? bodyTracking = null,
            FeatureTiming bodyTrackingTiming = default,
            FaceRecognitionResult? faceRecognition = null,
            FeatureTiming faceRecognitionTiming = default)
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
            HandTracking = handTracking ?? HandTrackingResult.Unavailable(HandTrackingStatus.FrameUnavailable);
            HandTrackingTiming = handTrackingTiming;
            BodyTracking = bodyTracking ?? BodyTrackingResult.Unavailable(BodyTrackingStatus.FrameUnavailable);
            BodyTrackingTiming = bodyTrackingTiming;
            FaceRecognition = faceRecognition ?? FaceRecognitionResult.Unavailable(FaceRecognitionStatus.FrameUnavailable);
            FaceRecognitionTiming = faceRecognitionTiming;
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
        public HandTrackingResult HandTracking { get; }
        public BodyTrackingResult BodyTracking { get; }
        public FaceRecognitionResult FaceRecognition { get; }

        public FeatureTiming EmotionsTiming { get; }
        public FeatureTiming EyeTrackingTiming { get; }
        public FeatureTiming SpeechToTextTiming { get; }
        public FeatureTiming HeartRateTiming { get; }
        public FeatureTiming HandTrackingTiming { get; }
        public FeatureTiming BodyTrackingTiming { get; }
        public FeatureTiming FaceRecognitionTiming { get; }
    }
}
