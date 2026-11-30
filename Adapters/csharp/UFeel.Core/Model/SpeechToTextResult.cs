#nullable enable

namespace UFeel
{
    public enum SpeechToTextStatus
    {
        InternalError = 0,
        UnsupportedFeature = 2,
        Disabled = 3,
        Valid = 7,
        NoSpeech = 8,
    }

    /// <summary>The native side clears the text 3 s after the last recognized speech.</summary>
    public readonly struct SpeechToTextResult
    {
        private readonly string? text;

        public SpeechToTextResult(SpeechToTextStatus status, string text)
        {
            Status = status;
            this.text = text;
        }

        public SpeechToTextStatus Status { get; }
        public string Text => text ?? string.Empty;
        public bool IsValid => Status == SpeechToTextStatus.Valid;

        public static SpeechToTextResult Unavailable(SpeechToTextStatus status)
        {
            return new SpeechToTextResult(status, string.Empty);
        }
    }
}
