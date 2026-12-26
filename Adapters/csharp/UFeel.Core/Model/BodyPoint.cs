#nullable enable

namespace UFeel
{
    public readonly struct BodyPoint
    {
        public BodyPoint(float x, float y, float z, float visibility)
        {
            X = x;
            Y = y;
            Z = z;
            Visibility = visibility;
        }

        public float X { get; }
        public float Y { get; }
        public float Z { get; }

        /// <summary>Gets how sure it is that the point is inside the frame and not hidden (0..1).</summary>
        public float Visibility { get; }
    }
}
