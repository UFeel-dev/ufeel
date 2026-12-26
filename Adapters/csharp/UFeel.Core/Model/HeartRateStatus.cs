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
        WrongPairingCode = 12,
    }
}
