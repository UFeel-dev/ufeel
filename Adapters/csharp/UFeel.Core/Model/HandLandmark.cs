#nullable enable

namespace UFeel
{
    /// <summary>Indexes of the 21 MediaPipe hand landmarks.</summary>
    public static class HandLandmark
    {
        public const int Count = 21;
        public const int Wrist = 0;
        public const int ThumbBase = 1;
        public const int ThumbTip = 4;
        public const int IndexBase = 5;
        public const int IndexTip = 8;
        public const int MiddleBase = 9;
        public const int MiddleTip = 12;
        public const int RingBase = 13;
        public const int RingTip = 16;
        public const int PinkyBase = 17;
        public const int PinkyTip = 20;

        /// <summary>Pairs of landmark indexes to draw the hand skeleton.</summary>
        public static readonly (int From, int To)[] Bones =
        {
            (0, 1), (1, 2), (2, 3), (3, 4),
            (0, 5), (5, 6), (6, 7), (7, 8),
            (5, 9), (9, 10), (10, 11), (11, 12),
            (9, 13), (13, 14), (14, 15), (15, 16),
            (13, 17), (0, 17), (17, 18), (18, 19), (19, 20),
        };
    }
}
