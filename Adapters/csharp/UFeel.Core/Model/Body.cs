#nullable enable

using System;
using System.Collections.Generic;

namespace UFeel
{
    /// <summary>
    /// The tracked body. <see cref="Landmarks"/> are normalized to the camera frame as the camera sees it (0..1, origin
    /// at the top-left corner), <see cref="WorldLandmarks"/> are in metres around the hips.
    /// <see cref="PositionX"/> and <see cref="PositionY"/> place the middle of the shoulders on the mirrored picture.
    /// </summary>
    public sealed class Body
    {
        public Body(
            float presence,
            FaceBox box,
            IReadOnlyList<BodyPoint> landmarks,
            IReadOnlyList<BodyPoint> worldLandmarks,
            float positionX,
            float positionY,
            float lean,
            BodyArm leftArm,
            BodyArm rightArm,
            BodyFeedback feedback,
            float trackedSeconds)
        {
            Presence = presence;
            Box = box;
            Landmarks = landmarks ?? throw new ArgumentNullException(nameof(landmarks));
            WorldLandmarks = worldLandmarks ?? throw new ArgumentNullException(nameof(worldLandmarks));
            PositionX = positionX;
            PositionY = positionY;
            Lean = lean;
            LeftArm = leftArm;
            RightArm = rightArm;
            Feedback = feedback;
            TrackedSeconds = trackedSeconds;
        }

        public float Presence { get; }
        public FaceBox Box { get; }
        public IReadOnlyList<BodyPoint> Landmarks { get; }
        public IReadOnlyList<BodyPoint> WorldLandmarks { get; }
        public float PositionX { get; }
        public float PositionY { get; }

        /// <summary>Gets the tilt of the shoulders in degrees, positive toward the player's right.</summary>
        public float Lean { get; }

        public BodyArm LeftArm { get; }
        public BodyArm RightArm { get; }
        public BodyFeedback Feedback { get; }
        public float TrackedSeconds { get; }
    }
}
