#nullable enable

namespace UFeel
{
    /// <summary>Indexes of the main MediaPipe pose landmarks, out of 33. Left and right are the player's own.</summary>
    public static class BodyLandmark
    {
        public const int Count = 33;
        public const int Nose = 0;
        public const int LeftEar = 7;
        public const int RightEar = 8;
        public const int LeftShoulder = 11;
        public const int RightShoulder = 12;
        public const int LeftElbow = 13;
        public const int RightElbow = 14;
        public const int LeftWrist = 15;
        public const int RightWrist = 16;
        public const int LeftHip = 23;
        public const int RightHip = 24;
        public const int LeftKnee = 25;
        public const int RightKnee = 26;
        public const int LeftAnkle = 27;
        public const int RightAnkle = 28;

        /// <summary>Pairs of landmark indexes to draw the body skeleton.</summary>
        public static readonly (int From, int To)[] Bones =
        {
            (11, 12), (11, 13), (13, 15), (12, 14), (14, 16),
            (11, 23), (12, 24), (23, 24),
            (23, 25), (25, 27), (24, 26), (26, 28),
        };
    }
}
