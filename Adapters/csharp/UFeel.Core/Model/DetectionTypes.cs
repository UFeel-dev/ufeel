#nullable enable

using System;

namespace UFeel
{
    public static class DetectionTypes
    {
        public const DetectionType All =
            DetectionType.Emotions |
            DetectionType.EyeTracking |
            DetectionType.SpeechToText |
            DetectionType.HeartRate |
            DetectionType.HandTracking |
            DetectionType.BodyTracking |
            DetectionType.FaceRecognition;

        /// <summary>Features that consume camera frames.</summary>
        public const DetectionType Image =
            DetectionType.Emotions | DetectionType.EyeTracking | DetectionType.FaceRecognition | Motion;

        /// <summary>Features that follow a movement, so they need every camera frame.</summary>
        public const DetectionType Motion = DetectionType.HandTracking | DetectionType.BodyTracking;

        public static readonly DetectionType[] Each =
        {
            DetectionType.Emotions,
            DetectionType.EyeTracking,
            DetectionType.SpeechToText,
            DetectionType.HeartRate,
            DetectionType.HandTracking,
            DetectionType.BodyTracking,
            DetectionType.FaceRecognition,
        };

        public static int IndexOf(DetectionType feature)
        {
            for (int i = 0; i < Each.Length; i++)
            {
                if (Each[i] == feature)
                    return i;
            }

            throw new ArgumentOutOfRangeException(nameof(feature), feature, "Expected a single feature.");
        }

        public static bool Includes(this DetectionType value, DetectionType feature) => (value & feature) != 0;
    }
}
