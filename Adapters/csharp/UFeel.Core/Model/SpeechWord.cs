#nullable enable

using System;

namespace UFeel
{
    public readonly struct SpeechWord
    {
        public const string UnknownText = "[unk]";

        public SpeechWord(string text, float confidence, float startSeconds, float endSeconds)
        {
            Text = text ?? throw new ArgumentNullException(nameof(text));
            Confidence = confidence;
            StartSeconds = startSeconds;
            EndSeconds = endSeconds;
        }

        public string Text { get; }

        /// <summary>Gets the recognizer confidence from 0 to 1. Partial words report 1.</summary>
        public float Confidence { get; }

        public float StartSeconds { get; }
        public float EndSeconds { get; }

        /// <summary>Gets a value indicating whether the speech was outside the vocabulary.</summary>
        public bool IsUnknown => Text == UnknownText;
    }
}
