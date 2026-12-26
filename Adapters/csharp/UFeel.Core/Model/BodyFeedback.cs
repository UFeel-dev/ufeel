#nullable enable

using System;

namespace UFeel
{
    /// <summary>How the player should move to keep the arms tracked. Edges are those of the mirrored view.</summary>
    [Flags]
    public enum BodyFeedback
    {
        None = 0,
        TooClose = 1 << 0,
        TooFar = 1 << 1,
        LeftEdge = 1 << 2,
        RightEdge = 1 << 3,
        TopEdge = 1 << 4,
        BottomEdge = 1 << 5,
    }
}
