# Eye tracking

> [<- Back to README](../README.md)

UFeel estimates where the player looks on the screen from the camera frames. The MediaPipe models in `models/EyeTracking/` run with TensorFlow Lite.

| File | Content |
| --- | --- |
| `face_detection_short.tflite` | BlazeFace face detector, 128x128 input |
| `face_landmark.tflite` | 468 face landmarks with relative depth, and a face presence score. 192x192 input |
| `iris_landmark.tflite` | 71 eye contour and 5 iris landmarks of one eye. 64x64 input |

## Pipeline

1. [FaceDetection](../Library/src/EyeTracking/IrisDetection/FaceDetection.cpp) letterboxes the frame into the detector input and keeps the best face. Its square region is turned by the detected eyes.
2. [FaceLandmark](../Library/src/EyeTracking/IrisDetection/FaceLandmark.cpp) runs the landmark model on that region, cropped upright. The next frame reuses the region around the landmarks, so the detector only runs again when the presence score drops below 0.5.
3. [IrisLandmark](../Library/src/EyeTracking/IrisDetection/IrisLandmark.cpp) crops each eye upright around its corners and runs the iris model on both eyes in parallel.
4. [EyeTrackingGeometry](../Library/src/EyeTracking/EyeTrackingGeometry.cpp) looks at the face through a virtual camera centered on the eyes, which removes the perspective. It builds the head axes from 10 symmetric landmark pairs, places an eyeball behind the eye corners, and intersects it with the line of sight through the iris to get the horizontal gaze angle.
5. [EyeAnatomy](../Library/src/EyeTracking/EyeAnatomy.cpp) keeps the position and size of each eyeball in the head, and the resting angles of the eyes. The iris model moves its eye contour with the iris, so a position measured on the current frame would hide part of the movement. The anatomy is averaged over the last minute, or frozen by a calibration. It is learned again after 2 s without a face. The vertical gaze angle comes from the height of the upper eyelid (80%) and of the iris (20%) in the eye contour, because the iris model barely follows vertical eye movements.
6. [EyeTrackingDetector](../Library/src/EyeTracking/EyeTrackingDetector.cpp) turns it into features: eye angles in the head, head angles, viewing ray and face size. A calibration maps them to the screen, the drift correction applies, and the filter gives `x`/`y`. `recordedX`/`recordedY` are unfiltered.
7. [EyeTrackingFilter](../Library/src/EyeTracking/EyeTrackingFilter.cpp) averages the last 0.4 s of a fixation. Two measurements in a row far from it, on the same side, start a new fixation. A single one is ignored.

Blinks come from the eye contour opening ([EyeBlinkTracker](../Library/src/EyeTracking/EyeBlinkTracker.cpp)).

## Gaze direction

[EyeGazeDirection](../Library/src/EyeTracking/EyeGazeDirection.cpp) gives `gazeX`/`gazeY` and the direction flags. A flag starts at 0.6 and ends at 0.3.

- **Without a calibration**: the gaze angle relative to a neutral pose, 1 at 0.12 rad (7 degrees) sideways and 0.11 rad up or down. The neutral pose is the median of the recent samples. Samples far enough from it to raise a flag count 3 times less, so a look held to the side stays there for up to 30 s. The head weight adds the head rotation.
- **With a calibration**: the calibrated position, from -1 to 1 across the screen. The head weight has no effect.

## Calibration

1. `ufeel_begin_eye_tracking_calibration` starts recording.
2. For each target the host calls `ufeel_set_eye_tracking_calibration_target` with its screen position (0..1). Samples are kept from 1 s after each change, up to 300 per target. A target needs 15, the fit needs 9 targets that cover the screen.
3. `ufeel_finish_eye_tracking_calibration` fits [EyeTrackingCalibrationModel](../Library/src/EyeTracking/EyeTrackingCalibrationModel.cpp):
   - The eye anatomy is the median over all samples, including the angle at which each eye rests.
   - Eye gain per axis: within a target, the eyes turn against the head, and the slope gives the gain of the measured eye angles. It stays near 1 when the head barely moved.
   - Gaze angle = gain * eye angle + head angle, projected on the camera plane along the viewing ray and scaled by the face size, so head rotation, position and distance are compensated. The vertical head angle counts half, because the eyelid height already changes with it.
   - Robust mean per target, then a quadratic ridge mapping to the screen. Leave-one-out validation fails the calibration when the mean error exceeds 0.4 or one target 0.6.
4. Profiles use version 8. Older profiles do not load.

The adapters' `EyeTrackingCalibration` shows the 9 targets of a 3x3 grid, the outer ones at 5% of the screen from its edges. In a simulation, this lowers the error in the corners by about 13% compared with 10%.

## Drift correction

When the player confirms a target they look at, for example a menu item selected by dwell, the host calls `ufeel_correct_eye_tracking_drift` with its position. The median of the estimates of the last 0.5 s becomes a sample of the [correction](../Library/src/EyeTracking/EyeTrackingDriftCorrection.cpp), which keeps the last 24 samples, older ones fading over 5 minutes. Each sample corrects the estimates around it, fading out over about 0.3 screen widths. Once the samples span 0.4 of the screen on both axes, an affine correction of the whole screen is fitted on them too. It returns `UFEEL_STATUS_INVALID_STATE` without a calibration or a recent estimate. A calibration, a profile load or `ufeel_reset_eye_tracking_drift_correction` removes it.

## Accuracy

Two recordings of one player, with and without glasses, 58 cm from a 29 cm wide laptop screen, replayed with `ufeel_gaze_eval`. Mean error after a 9 target calibration, in degrees (1 degree is about 1 cm on this screen):

| Player after calibration | With glasses | Without glasses |
| --- | --- | --- |
| Same pose | 2.0 | 3.1 |
| Following a moving dot | 2.8 | 3.4 |
| About half the distance | 2.2 | 5.0, 27% of frames lost |
| Further away | 4.0, 23% of frames lost | 3.0 |
| Head turned or tilted by about 30 degrees | 8 to 14, up to 89% of frames lost | 6 to 14, up to 97% of frames lost |

Moving the head while calibrating does not improve these results.

Without a calibration, the direction flags are right in 90% and 72% of the frames, head straight.

The unit tests use [SimulatedFace](../tests/unit/cpp/include/Library/EyeTracking/TestSupport/SimulatedFace.hpp), a 3D head tuned on these recordings. It catches regressions and does not predict the accuracy on a player, which the [gaze recorder](../Tools/TOOLS.md#gaze-evaluation) measures.
