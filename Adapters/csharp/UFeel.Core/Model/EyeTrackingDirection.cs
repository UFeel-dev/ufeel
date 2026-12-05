#nullable enable

using System;

namespace UFeel
{
    [Flags]
    public enum EyeTrackingDirection
    {
        None = 0,
        Left = 1 << 0,
        Right = 1 << 1,
        Up = 1 << 2,
        Down = 1 << 3,
        Center = 1 << 4,
    }
}
