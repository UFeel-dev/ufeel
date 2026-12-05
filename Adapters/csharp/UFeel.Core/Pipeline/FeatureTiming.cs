#nullable enable

using System;

namespace UFeel
{
    public readonly struct FeatureTiming
    {
        public FeatureTiming(long capturedAt, TimeSpan processingTime)
        {
            CapturedAt = capturedAt;
            ProcessingTime = processingTime;
        }

        /// <summary>
        /// Gets the <see cref="Clock"/> timestamp of the frame, or of the reading for features without frames.
        /// 0 until the feature gives a result.
        /// </summary>
        public long CapturedAt { get; }

        public TimeSpan ProcessingTime { get; }

        public bool HasResult => CapturedAt != 0;
    }
}
