# Hand tracking

> [<- Back to README](../README.md)

UFeel tracks up to two hands in the camera frames and turns them into a screen pointer, pinches, swipes and gestures. The MediaPipe models in `models/HandTracking/` run with TensorFlow Lite, accelerated by XNNPACK.

| File | Content |
| --- | --- |
| `palm_detection_full.tflite` | Palm detector, 192x192 input |
| `hand_landmark_full.tflite` | 21 hand landmarks in the image and in meters, presence and handedness scores. 224x224 input |
| `gesture_embedder.tflite` | Gesture embedding from the landmarks and handedness |
| `canned_gesture_classifier.tflite` | 8 gesture scores from the embedding |

## Pipeline

1. [PalmDetectionModel](../Library/src/HandTracking/PalmDetectionModel.cpp) letterboxes the frame and decodes 2016 anchors, keeping palms scored 0.5 or more after weighted non-maximum suppression (overlap 0.3). It runs on every frame for 3 s after the last hand is lost, and every 100 ms otherwise while fewer hands than the maximum are tracked.
2. [HandRegion](../Library/src/HandTracking/HandRegion.cpp) turns each palm into a square crop rotated from the wrist toward the middle finger, 2.6 times the palm box.
3. [HandLandmarkModel](../Library/src/HandTracking/HandLandmarkModel.cpp) runs the landmark model on that crop. The next frame reuses the region around 12 palm and finger-base landmarks, so the palm detector is skipped. A presence below 0.35 drops the hand (0.5 is needed for a new one), and a hand overlapping another one by half is a duplicate.
4. [HandTrackingDetector](../Library/src/HandTracking/HandTrackingDetector.cpp) keeps each hand's id through gaps under 0.4 s, such as the motion blur of a fast move, and averages its handedness over the frames it was seen.
5. [HandSmoother](../Library/src/HandTracking/HandSmoother.cpp) applies a One Euro filter to every landmark, scaled to the hand size so that a far hand is smoothed like a near one.
6. [HandGestureModel](../Library/src/HandTracking/HandGestureModel.cpp) scores the gestures. [HandFingers](../Library/src/HandTracking/HandFingers.cpp) measures the curl of each finger from the world landmarks.
7. [HandInteraction](../Library/src/HandTracking/HandInteraction.cpp) builds the pointer, pinch, swipes, held gesture and placement feedback.

Landmarks are reported as the camera sees the frame. Everything the player acts on (pointer, swipes, edges, handedness) is mirrored, so it matches the view of a mirror.

## Interaction

| Output | How it is computed |
| --- | --- |
| Pointer | Center of the palm, mapped from the pointer area to the screen (0..1). The default area is x 0.15, y 0.1, width 0.7, height 0.6 of the mirrored view, so the arm can rest. `ufeel_set_hand_tracking_pointer_area` changes it. |
| Velocity | Pointer speed in screens per second, averaged over 50 ms |
| Finger curl | 0 for a straight finger, 1 for a fully bent one. A finger is extended below 0.4 |
| Pinch | Thumb tip to index tip distance in the image, in palm lengths: strength 1 at 0.3, 0 at 0.85. Starts below 0.35 with the index not curled, ends when it stays above 0.5. `pinchCount` grows on each pinch |
| Swipe | A move of 1.5 palm lengths or more, at 6.5 palm lengths per second or faster, mostly along one axis and not while pinching. One per 0.4 s. `swipeCount` grows on each swipe |
| Gesture | `None`, `Closed_Fist`, `Open_Palm`, `Pointing_Up`, `Thumb_Down`, `Thumb_Up`, `Victory` or `ILoveYou`, scored 0.5 or more and held 0.1 s |
| Feedback | Flags telling the player to move closer, farther, or away from an edge of the view. Too close above a palm length of 0.35 frame heights, too far below 0.06 |

The counters let a host that reads less often than the frames arrive miss no pinch or swipe.

## Adapters

`DetectionType.HandTracking` / `DetectionType::HandTracking` runs on every camera frame, up to 100 per second, or up to 20 per second in `PerformanceMode` `Light`. Emotions, eye tracking and face recognition share the frames, the most overdue one running.
