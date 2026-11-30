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
        public HeartRateResult(HeartRateStatus status, uint bpm)
        {
            Status = status;
            Bpm = bpm;
        }

        public HeartRateStatus Status { get; }
        public uint Bpm { get; }
        public bool IsValid => Status == HeartRateStatus.Valid;

        public static HeartRateResult Unavailable(HeartRateStatus status) => new(status, 0);
    }
}
