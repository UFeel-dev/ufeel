#nullable enable

using System;

namespace UFeel
{
    [Flags]
    public enum EyeState
    {
        None = 0,
        Tracked = 1 << 0,
        LeftClosed = 1 << 1,
        RightClosed = 1 << 2,
    }
}
