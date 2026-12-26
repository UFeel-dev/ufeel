#nullable enable

namespace UFeel
{
    /// <summary>Smoothed, -1..1, 0 is the neutral midpoint.</summary>
    public readonly struct Affect
    {
        public Affect(float valence, float arousal, AffectSource source)
        {
            Valence = valence;
            Arousal = arousal;
            Source = source;
        }

        public float Valence { get; }

        public float Arousal { get; }

        public AffectSource Source { get; }
    }
}
