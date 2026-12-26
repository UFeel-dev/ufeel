#nullable enable

using System;

namespace UFeel
{
    [Flags]
    public enum HandFingers
    {
        None = 0,
        Thumb = 1 << 0,
        Index = 1 << 1,
        Middle = 1 << 2,
        Ring = 1 << 3,
        Pinky = 1 << 4,
        All = Thumb | Index | Middle | Ring | Pinky,
    }
}
