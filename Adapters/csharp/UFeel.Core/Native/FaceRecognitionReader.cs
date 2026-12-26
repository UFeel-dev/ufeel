#nullable enable

using System;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class FaceRecognitionReader : IDisposable
    {
        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_face_recognition_result,
            NativeMethods.ufeel_free_face_recognition_result,
            "face-recognition");

        public FaceRecognitionResult Read(IntPtr processor)
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_face_recognition_result(processor, buffer.Pointer);
            if (status == UFeelStatus.UnsupportedFeature)
                return FaceRecognitionResult.Unavailable(FaceRecognitionStatus.UnsupportedFeature);

            UFeelException.ThrowUnless(status, UFeelStatus.NoFaceRecognition, "retrieve the recognized person");

            NativeFaceRecognitionResult result = Marshal.PtrToStructure<NativeFaceRecognitionResult>(buffer.Pointer);

            if (!Enum.IsDefined(typeof(FaceRecognitionStatus), result.Status))
                throw new InvalidOperationException($"Unknown native face-recognition status ({result.Status}).");

            return new FaceRecognitionResult(
                (FaceRecognitionStatus)result.Status,
                result.PersonId,
                result.Similarity,
                result.RememberProgress,
                new FaceBox(result.Face.X, result.Face.Y, result.Face.Width, result.Face.Height));
        }

        public void Dispose() => buffer.Dispose();
    }
}
