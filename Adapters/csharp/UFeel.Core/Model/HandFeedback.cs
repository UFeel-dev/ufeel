#nullable enable

using System;

namespace UFeel
{
    /// <summary>How the player should move the hand to keep it tracked. Edges are those of the mirrored view.</summary>
    [Flags]
    public enum HandFeedback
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
