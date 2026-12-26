#nullable enable

namespace UFeel
{
    public enum PerformanceMode
    {
        /// <summary>Hand, body and eye tracking follow every camera frame.</summary>
        Full = 0,

        /// <summary>Hand tracking, body tracking, eye tracking, emotions and face recognition run about half as often, for games that need the processor.</summary>
        Light = 1,
    }
}
