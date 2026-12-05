#nullable enable

using System;

namespace UFeel
{
    public static class EyeTrackingDirectionExtensions
    {
        /// <summary><see cref="Enum.HasFlag"/> boxes on Mono (Unity).</summary>
        public static bool HasDirection(this EyeTrackingDirection value, EyeTrackingDirection direction)
        {
            return (value & direction) != EyeTrackingDirection.None;
        }

        public static bool HasState(this EyeState value, EyeState state)
        {
            return (value & state) == state;
        }
    }
}
