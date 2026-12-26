#nullable enable

using System;
using System.Collections.Generic;

namespace UFeel
{
    public sealed class HandTrackingResult
    {
        private static readonly IReadOnlyList<Hand> NoHands = Array.Empty<Hand>();

        public HandTrackingResult(HandTrackingStatus status, IReadOnlyList<Hand> hands)
        {
            Status = status;
            Hands = hands ?? throw new ArgumentNullException(nameof(hands));
        }

        public HandTrackingStatus Status { get; }

        /// <summary>Gets the tracked hands, oldest first.</summary>
        public IReadOnlyList<Hand> Hands { get; }

        public bool IsValid => Status == HandTrackingStatus.Valid && Hands.Count > 0;

        /// <summary>Gets the hand tracked the longest, null without a hand.</summary>
        public Hand? Primary => Hands.Count > 0 ? Hands[0] : null;

        public static HandTrackingResult Unavailable(HandTrackingStatus status) => new(status, NoHands);

        public Hand? Find(int id)
        {
            foreach (Hand hand in Hands)
            {
                if (hand.Id == id)
                    return hand;
            }

            return null;
        }

        public Hand? Find(Handedness handedness)
        {
            foreach (Hand hand in Hands)
            {
                if (hand.Handedness == handedness)
                    return hand;
            }

            return null;
        }
    }
}
