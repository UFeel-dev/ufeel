#nullable enable

namespace UFeel
{
    public enum AffectSource
    {
        None = 0,

        /// <summary>Derived from the emotion probabilities.</summary>
        Emotions = 1,

        /// <summary>Read from the face by the model.</summary>
        Model = 2,
    }
}
