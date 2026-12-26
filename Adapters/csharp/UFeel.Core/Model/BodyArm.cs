#nullable enable

namespace UFeel
{
    public readonly struct BodyArm
    {
        public BodyArm(float angle, float bend, float visibility)
        {
            Angle = angle;
            Bend = bend;
            Visibility = visibility;
        }

        /// <summary>
        /// Gets the direction of the arm in degrees, 0 hanging down, 90 straight out to its own side, 180 straight up.
        /// Past 180 or under 0 it crosses to the other side of the body.
        /// </summary>
        public float Angle { get; }

        /// <summary>Gets the bend of the elbow in degrees, 0 for a straight arm.</summary>
        public float Bend { get; }

        public float Visibility { get; }
    }
}
