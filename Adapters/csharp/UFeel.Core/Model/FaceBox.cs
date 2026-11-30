#nullable enable

namespace UFeel
{
    /// <summary>Normalized to the camera frame (0..1, origin top-left).</summary>
    public readonly struct FaceBox
    {
        public FaceBox(float x, float y, float width, float height)
        {
            X = x;
            Y = y;
            Width = width;
            Height = height;
        }

        public float X { get; }
        public float Y { get; }
        public float Width { get; }
        public float Height { get; }
    }
}
