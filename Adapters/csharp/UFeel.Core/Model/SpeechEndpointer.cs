#nullable enable

namespace UFeel
{
    public enum SpeechEndpointerMode
    {
        Default = 0,
        Fast = 1,
        Slow = 2,
        VerySlow = 3,
    }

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

        public SpeechEndpointerMode Mode { get; }

        /// <summary>Gets the silence that closes an utterance.</summary>
        public float EndSilenceSeconds { get; }

        /// <summary>Gets the silence allowed before the speech starts.</summary>
        public float StartMaxSeconds { get; }

        /// <summary>Gets the longest utterance.</summary>
        public float MaxSeconds { get; }
    }
}
