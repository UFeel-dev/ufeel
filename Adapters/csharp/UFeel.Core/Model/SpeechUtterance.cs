#nullable enable

using System;
using System.Collections.Generic;

namespace UFeel
{
    /// <summary>
    /// A hypothesis of one utterance. Partials of the same <see cref="Id"/> come while the player
    /// speaks, each with a different text, then one final.
    /// </summary>
    public sealed class SpeechUtterance
    {
        public SpeechUtterance(
            long id,
            bool isFinal,
            string text,
            IReadOnlyList<SpeechWord> words,
            float peakLevel,
            float meanLevel,
            long timestampMilliseconds)
        {
            Id = id;
            IsFinal = isFinal;
            Text = text ?? throw new ArgumentNullException(nameof(text));
            Words = words ?? throw new ArgumentNullException(nameof(words));
            PeakLevel = peakLevel;
            MeanLevel = meanLevel;
            TimestampMilliseconds = timestampMilliseconds;
        }

        public long Id { get; }
        public bool IsFinal { get; }

        /// <summary>Gets the recognized text without the unknown words.</summary>
        public string Text { get; }

        public IReadOnlyList<SpeechWord> Words { get; }

        /// <summary>Gets the loudest microphone RMS level of the utterance, from 0 to 1.</summary>
        public float PeakLevel { get; }

        public float MeanLevel { get; }

        /// <summary>Gets the native steady clock time of the event.</summary>
        public long TimestampMilliseconds { get; }
    }
}
