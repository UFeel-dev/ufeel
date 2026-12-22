# Body tracking

> [<- Back to README](../README.md)

UFeel tracks the body of one player in the camera frames and measures where each arm points. The MediaPipe models in `models/BodyTracking/` run with TensorFlow Lite, accelerated by XNNPACK.

| File | Content |
| --- | --- |
| `pose_detector.tflite` | Body detector, 224x224 input |
| `pose_landmarks_full.tflite` | 33 body landmarks in the image and in metres, with the visibility of each, and a presence score. 256x256 input |

## Pipeline

1. [BodyDetectionModel](../Library/src/BodyTracking/BodyDetectionModel.cpp) letterboxes the frame and decodes 2254 anchors, keeping bodies scored 0.5 or more after weighted non-maximum suppression (overlap 0.3). It runs once a second while a body is tracked, on every frame for 3 s after the body is lost, then every 100 ms until one shows.
2. [BodyRegion](../Library/src/BodyTracking/BodyRegion.cpp) turns the hips and the top of the head into a rotated square crop around the whole body.
3. [BodyLandmarkModel](../Library/src/BodyTracking/BodyLandmarkModel.cpp) runs the landmark model on that crop and refines each landmark with the heatmap of the model. Two extra points give the crop of the next frame, so the detector is skipped.
4. [BodyTrackingDetector](../Library/src/BodyTracking/BodyTrackingDetector.cpp) starts with the largest body and stays on it when somebody else passes. It drops a body with a presence below 0.5 or without a visible shoulder, and moves to another one when the detector sees people but none where it is tracking. A One Euro filter smooths the landmarks, and a gap under 0.4 s does not restart it.
5. [BodyPose](../Library/src/BodyTracking/BodyPose.cpp) measures the arms, the position, the lean and the placement feedback.

Landmarks are reported as the camera sees the frame. The position and the edges are mirrored, so they match the view of a mirror. Left and right are the player's own.

## Outputs

| Output | How it is computed |
| --- | --- |
| Arm angle | Direction from the shoulder to the wrist in the picture: 0 degrees hanging down, 90 straight out to its own side, 180 straight up. Past 180 or under 0, down to -90, the arm crosses to the other side. The elbow replaces a wrist that is hidden or too close to the shoulder |
| Arm bend | Bend of the elbow in degrees from the world landmarks, 0 for a straight arm |
| Position | Middle of the shoulders on the mirrored picture (0..1) |
| Lean | Tilt of the shoulders in degrees, positive toward the player's right |
| Feedback | Flags telling the player to step back, come closer, or move away from an edge of the view. Too close when the shoulders span more than 0.6 of the frame width, too far under 0.06 |

The head and both shoulders must be in the frame. The legs can stay out of it.

## Limits

- One player at a time.
- The detector needs to see the face or the shoulders to find a body, so arms crossed in front of the head can delay the first detection.
- After the player leaves, the model can keep reporting a body where the background looks like one.

## Adapters

`DetectionType.BodyTracking` / `DetectionType::BodyTracking` runs on every camera frame, like [hand tracking](hand-tracking.md#adapters).
