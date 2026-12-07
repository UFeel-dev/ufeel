#nullable enable

using System;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class SpeechUtteranceReader : IDisposable
    {
        private static readonly int WordSize = Marshal.SizeOf<NativeSpeechWord>();

        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_speech_utterance,
            NativeMethods.ufeel_free_speech_utterance,
            "speech utterance");

        public SpeechUtterance? Poll(IntPtr processor)
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_poll_speech_utterance(processor, buffer.Pointer);
            if (status is UFeelStatus.NoSpeech or UFeelStatus.UnsupportedFeature)
                return null;

            UFeelException.ThrowIfFailed(status, "poll the speech utterances");

            NativeSpeechUtterance result = Marshal.PtrToStructure<NativeSpeechUtterance>(buffer.Pointer);
            if (result.Text == IntPtr.Zero || result.WordCount < 0 || (result.WordCount > 0 && result.Words == IntPtr.Zero))
                throw new InvalidOperationException("The native speech utterance has an invalid buffer.");

            SpeechWord[] words = new SpeechWord[result.WordCount];
            for (int i = 0; i < words.Length; i++)
            {
                NativeSpeechWord word = Marshal.PtrToStructure<NativeSpeechWord>(
                    IntPtr.Add(result.Words, checked(i * WordSize)));
                string text = Marshal.PtrToStringUTF8(word.Word)
                    ?? throw new InvalidOperationException("The native speech utterance has a null word.");
                words[i] = new SpeechWord(text, word.Confidence, word.Start, word.End);
            }

            return new SpeechUtterance(
                result.UtteranceId,
                result.IsFinal != 0,
                Marshal.PtrToStringUTF8(result.Text) ?? string.Empty,
                words,
                result.PeakLevel,
                result.MeanLevel,
                result.TimestampMilliseconds);
        }

        public void Dispose() => buffer.Dispose();
    }
}
