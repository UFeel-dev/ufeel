#nullable enable

using System;
using System.Collections.Generic;

namespace UFeel
{
    /// <summary>
    /// One tracked hand. <see cref="Landmarks"/> are normalized to the camera frame as the camera sees it (0..1, origin
    /// top-left), Z on the scale of X and negative toward the camera. <see cref="WorldLandmarks"/> are in metres around
    /// the hand centre. <see cref="PointerX"/> and <see cref="PointerY"/> place the palm on the screen (0..1), mirrored
    /// so that the pointer follows the hand.
    /// </summary>
    public sealed class Hand
    {
        public Hand(
            int id,
            Handedness handedness,
            float handednessScore,
            float presence,
            FaceBox box,
            IReadOnlyList<HandPoint> landmarks,
            IReadOnlyList<HandPoint> worldLandmarks,
            float pointerX,
            float pointerY,
            float velocityX,
            float velocityY,
            HandGesture gesture,
            float gestureScore,
            HandFingers extendedFingers,
            IReadOnlyList<float> fingerCurl,
            float pinchStrength,
            bool isPinching,
            uint pinchCount,
            HandSwipe lastSwipe,
            uint swipeCount,
            HandFeedback feedback,
            float trackedSeconds)
        {
            Id = id;
            Handedness = handedness;
            HandednessScore = handednessScore;
            Presence = presence;
            Box = box;
            Landmarks = landmarks ?? throw new ArgumentNullException(nameof(landmarks));
            WorldLandmarks = worldLandmarks ?? throw new ArgumentNullException(nameof(worldLandmarks));
            PointerX = pointerX;
            PointerY = pointerY;
            VelocityX = velocityX;
            VelocityY = velocityY;
            Gesture = gesture;
            GestureScore = gestureScore;
            ExtendedFingers = extendedFingers;
            FingerCurl = fingerCurl ?? throw new ArgumentNullException(nameof(fingerCurl));
            PinchStrength = pinchStrength;
            IsPinching = isPinching;
            PinchCount = pinchCount;
            LastSwipe = lastSwipe;
            SwipeCount = swipeCount;
            Feedback = feedback;
            TrackedSeconds = trackedSeconds;
        }

        /// <summary>Gets the id, kept while the hand is tracked and through gaps under 0.4 s.</summary>
        public int Id { get; }

        public Handedness Handedness { get; }
        public float HandednessScore { get; }
        public float Presence { get; }
        public FaceBox Box { get; }
        public IReadOnlyList<HandPoint> Landmarks { get; }
        public IReadOnlyList<HandPoint> WorldLandmarks { get; }
        public float PointerX { get; }
        public float PointerY { get; }

        /// <summary>Gets the pointer speed in screens per second.</summary>
        public float VelocityX { get; }

        public float VelocityY { get; }

        /// <summary>Gets the gesture held for 0.1 s.</summary>
        public HandGesture Gesture { get; }

        public float GestureScore { get; }
        public HandFingers ExtendedFingers { get; }

        /// <summary>Gets 0 for a straight finger and 1 for a fully bent one, thumb first.</summary>
        public IReadOnlyList<float> FingerCurl { get; }

        /// <summary>Gets 0 with thumb and index apart, 1 when they touch.</summary>
        public float PinchStrength { get; }

        public bool IsPinching { get; }

        /// <summary>Gets the number of pinches so far, so that a pinch between two reads is not missed.</summary>
        public uint PinchCount { get; }

        public HandSwipe LastSwipe { get; }

        /// <summary>Gets the number of swipes so far, so that a swipe between two reads is not missed.</summary>
        public uint SwipeCount { get; }

        public HandFeedback Feedback { get; }
        public float TrackedSeconds { get; }

        public bool IsExtended(HandFingers finger) => (ExtendedFingers & finger) == finger;
    }
}
