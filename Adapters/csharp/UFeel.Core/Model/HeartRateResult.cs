#nullable enable

namespace UFeel
{
    public enum HeartRateStatus
    {
        InternalError = 0,
        UnsupportedFeature = 2,
        Valid = 7,
        NoData = 8,
        RequestFailed = 9,
        JsonParseError = 10,
        JsonParseOutOfRange = 11,
    }

    public readonly struct HeartRateResult
    {
        public HeartRateResult(HeartRateStatus status, uint bpm, float? variabilityMilliseconds = null)
        {
            Status = status;
            Bpm = bpm;
            VariabilityMilliseconds = variabilityMilliseconds;
        }

        public HeartRateStatus Status { get; }
        public uint Bpm { get; }

        /// <summary>Gets the RMSSD of the last minute's RR intervals, which drops under stress. Null without RR intervals (Bluetooth sources only).</summary>
        public float? VariabilityMilliseconds { get; }
        public bool IsValid => Status == HeartRateStatus.Valid;

        public static HeartRateResult Unavailable(HeartRateStatus status) => new(status, 0);
    }
}
