#nullable enable

namespace UFeel
{
    public enum PerformanceMode
    {
        /// <summary>Hand and body tracking follow every camera frame.</summary>
        Full = 0,

        /// <summary>Hand tracking, body tracking, emotions and face recognition run about half as often, for games that need the processor.</summary>
        Light = 1,
    }
}
