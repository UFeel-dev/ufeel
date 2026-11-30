#nullable enable

using System;
using System.Collections.Generic;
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

    public enum EmotionType
    {
        None,
        Angry,
        Disgusted,
        Fearful,
        Happy,
        Neutral,
        Sad,
        Surprised,
    }

    public readonly struct EmotionResult
    {
        private static readonly IReadOnlyDictionary<string, float> NoScores =
            new Dictionary<string, float>();

        private readonly IReadOnlyDictionary<string, float>? scores;
        private readonly IReadOnlyDictionary<string, float>? probabilities;

        public EmotionResult(
            EmotionStatus status,
            IReadOnlyDictionary<string, float> scores,
            IReadOnlyDictionary<string, float>? probabilities = null,
            FaceBox? face = null)
        {
            Status = status;
            this.scores = scores;
            this.probabilities = probabilities;
            Face = face;
            Dominant = FindDominant(scores);
        }

        public EmotionStatus Status { get; }

        /// <summary>Gets the smoothed emotions that passed their threshold, keyed by native label, lowercase (e.g. "happy").</summary>
        public IReadOnlyDictionary<string, float> Scores => scores ?? NoScores;

        /// <summary>Gets every emotion's probability for the processed frame, keyed like <see cref="Scores"/>.</summary>
        public IReadOnlyDictionary<string, float> Probabilities => probabilities ?? NoScores;

        /// <summary>Gets the detected face, null without one.</summary>
        public FaceBox? Face { get; }

        /// <summary>Gets the dominant emotion, null without a valid face.</summary>
        public EmotionType? Dominant { get; }

        public bool IsValid => Status == EmotionStatus.Valid;

        public bool FacePresent =>
            Status is EmotionStatus.Valid or EmotionStatus.NoEmotion or EmotionStatus.Calibrating;

        public static EmotionResult Unavailable(EmotionStatus status) => new(status, NoScores);

        public static EmotionType Parse(string label)
        {
            return label.Length > 0 && char.IsLetter(label[0]) &&
                Enum.TryParse(label, true, out EmotionType type) && type != EmotionType.None
                ? type
                : EmotionType.None;
        }

        private static EmotionType? FindDominant(IReadOnlyDictionary<string, float> scores)
        {
            EmotionType? dominant = null;
            float best = float.NegativeInfinity;

            foreach (KeyValuePair<string, float> score in scores)
            {
                EmotionType type = Parse(score.Key);
                if (type == EmotionType.None || score.Value <= best)
                    continue;

                dominant = type;
                best = score.Value;
            }

            return dominant;
        }
    }
}
