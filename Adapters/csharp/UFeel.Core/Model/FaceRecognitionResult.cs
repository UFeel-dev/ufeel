#nullable enable

namespace UFeel
{
    public sealed class FaceRecognitionResult
    {
        public FaceRecognitionResult(
            FaceRecognitionStatus status,
            uint personId,
            float similarity,
            float rememberProgress,
            FaceBox face)
        {
            Status = status;
            PersonId = personId;
            Similarity = similarity;
            RememberProgress = rememberProgress;
            Face = face;
        }

        public FaceRecognitionStatus Status { get; }

        /// <summary>Gets the recognized person, 0 for nobody.</summary>
        public uint PersonId { get; }

        /// <summary>Gets the cosine similarity with the remembered face, 0 without a recognized face.</summary>
        public float Similarity { get; }

        /// <summary>Gets how much of the face is recorded (0..1) while the status is Remembering.</summary>
        public float RememberProgress { get; }

        /// <summary>Gets the face, zeroed without one.</summary>
        public FaceBox Face { get; }

        public bool IsValid => Status == FaceRecognitionStatus.Valid;

        public static FaceRecognitionResult Unavailable(FaceRecognitionStatus status) => new(status, 0, 0F, 0F, default);
    }
}
