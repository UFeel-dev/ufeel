#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class EmotionsReader : IDisposable
    {
        private static readonly int ItemSize = Marshal.SizeOf<NativeEmotion>();

        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_emotions_result,
            NativeMethods.ufeel_free_emotions_result,
            "emotions");

        public EmotionResult Read(IntPtr processor)
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_emotions_result(processor, buffer.Pointer);
            if (status is not UFeelStatus.Ok and
                not UFeelStatus.NoEmotions and
                not UFeelStatus.InvalidFrame)
            {
                throw new UFeelException(status, "retrieve emotion estimates");
            }

            NativeEmotionsResult result = Marshal.PtrToStructure<NativeEmotionsResult>(buffer.Pointer);

            if (!Enum.IsDefined(typeof(EmotionStatus), result.Status))
                throw new InvalidOperationException($"Unknown native emotion status ({result.Status}).");

            Dictionary<string, float> scores = ReadPairs(result.Emotions, result.Count);
            Dictionary<string, float> probabilities = ReadPairs(result.Scores, result.ScoreCount);
            FaceBox? face = result.HasFace != 0
                ? new FaceBox(result.Face.X, result.Face.Y, result.Face.Width, result.Face.Height)
                : null;

            if (!Enum.IsDefined(typeof(AffectSource), result.Affect.Source))
                throw new InvalidOperationException($"Unknown native affect source ({result.Affect.Source}).");

            AffectSource source = (AffectSource)result.Affect.Source;
            Affect? affect = source != AffectSource.None
                ? new Affect(result.Affect.Valence, result.Affect.Arousal, source)
                : null;

            return new EmotionResult((EmotionStatus)result.Status, scores, probabilities, face, affect);
        }

        private static Dictionary<string, float> ReadPairs(IntPtr pairs, int count)
        {
            if (count < 0 || (count > 0 && pairs == IntPtr.Zero))
                throw new InvalidOperationException("The native emotion result has an invalid score buffer.");

            Dictionary<string, float> values = new(count);
            for (int i = 0; i < count; i++)
            {
                NativeEmotion item = Marshal.PtrToStructure<NativeEmotion>(
                    IntPtr.Add(pairs, checked(i * ItemSize)));

                string name = Marshal.PtrToStringUTF8(item.Name) ??
                    throw new InvalidOperationException("The native emotion result has a null label.");

                values[name] = item.Value;
            }

            return values;
        }

        public void Dispose() => buffer.Dispose();
    }
}
