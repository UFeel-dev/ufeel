#nullable enable

namespace UFeel
{
    /// <summary>How the recognizer decides an utterance ended. Every delay must be positive.</summary>
    public readonly struct SpeechEndpointer
    {
        public SpeechEndpointer(
            SpeechEndpointerMode mode,
            float endSilenceSeconds,
            float startMaxSeconds = 5f,
            float maxSeconds = 20f)
        {
            Mode = mode;
            EndSilenceSeconds = endSilenceSeconds;
            StartMaxSeconds = startMaxSeconds;
            MaxSeconds = maxSeconds;
        }

        /// <summary>Gets the mode, which has no effect.</summary>
        public SpeechEndpointerMode Mode { get; }

        /// <summary>Gets the silence after the last word that closes an utterance. The speech model ends an utterance after 0.2 s at the earliest, up to 0.7 s when it is unsure of the last words.</summary>
        public float EndSilenceSeconds { get; }

        /// <summary>Gets the silence allowed before the speech starts, which has no effect.</summary>
        public float StartMaxSeconds { get; }

        /// <summary>Gets the longest utterance.</summary>
        public float MaxSeconds { get; }
    }
}
