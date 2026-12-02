# Eye tracking

> [<- Back to README](../README.md)

UFeel estimates where the player looks on the screen from the camera frames. The MediaPipe models in `models/EyeTracking/` run with TensorFlow Lite.

| File | Content |
| --- | --- |
| `face_detection_short.tflite` | BlazeFace face detector, 128×128 input |
| `face_landmark.tflite` | 468 face landmarks with relative depth, and a face presence score. 192×192 input |
| `iris_landmark.tflite` | 71 eye contour and 5 iris landmarks of one eye. 64×64 input |

## Pipeline

1. [FaceDetection](../Library/src/EyeTracking/IrisDetection/FaceDetection.cpp) letterboxes the frame into the detector input and keeps the best face. Its square region is turned by the detected eyes.
2. [FaceLandmark](../Library/src/EyeTracking/IrisDetection/FaceLandmark.cpp) runs the landmark model on that region, cropped upright. The next frame reuses the region around the landmarks, so the detector only runs again when the presence score drops below 0.5.
3. [IrisLandmark](../Library/src/EyeTracking/IrisDetection/IrisLandmark.cpp) crops each eye upright around its corners and runs the iris model on both eyes in parallel.
4. [EyeTrackingGeometry](../Library/src/EyeTracking/EyeTrackingGeometry.cpp) builds the head axes from 10 symmetric landmark pairs, places an eyeball behind the eye corners, and intersects it with the iris to get the gaze direction.
5. [EyeTrackingDetector](../Library/src/EyeTracking/EyeTrackingDetector.cpp) turns it into features: eye angles in the head, head angles, viewing ray and face size. A calibration maps them to the screen, the drift correction applies, and a One Euro [filter](../Library/src/EyeTracking/EyeTrackingFilter.cpp) gives `x`/`y`. `recordedX`/`recordedY` are unfiltered.

Blinks come from the eye contour opening ([EyeBlinkTracker](../Library/src/EyeTracking/EyeBlinkTracker.cpp)). The direction flags and `gazeX`/`gazeY` need no calibration ([EyeGazeDirection](../Library/src/EyeTracking/EyeGazeDirection.cpp)).

## Calibration

1. `ufeel_begin_eye_tracking_calibration` starts recording.
2. For each target the host calls `ufeel_set_eye_tracking_calibration_target` with its screen position (0..1). Samples are kept from 1 s after each change, up to 300 per target. A target needs 15, the fit needs 9 targets that cover the screen.
3. `ufeel_finish_eye_tracking_calibration` fits [EyeTrackingCalibrationModel](../Library/src/EyeTracking/EyeTrackingCalibrationModel.cpp):
   - Eye gain per axis: within a target, the eyes turn against the head, and the slope gives the gain of the measured eye angles. It stays near 1 when the head barely moved.
   - Gaze angle = gain × eye angle + head angle, projected on the camera plane along the viewing ray and scaled by the face size, so head rotation, position and distance are compensated.
   - Robust mean per target, then a quadratic ridge mapping to the screen. Leave-one-out validation fails the calibration when the mean error exceeds 0.4 or one target 0.6.
4. Profiles use version 7. Older profiles do not load: players recalibrate.

The adapters' `EyeTrackingCalibration` shows the 9 targets of a 3×3 grid, then the center again for 6 s while the player keeps looking at it and slowly turns their head. This last step measures the eye gain.

## Drift correction

When the player confirms a target they look at, for example a menu item selected by dwell, the host calls `ufeel_correct_eye_tracking_drift` with its position. The median of the estimates of the last 0.5 s becomes a sample of the [correction](../Library/src/EyeTracking/EyeTrackingDriftCorrection.cpp), which keeps the last 24 samples, older ones fading over 5 minutes. Each sample corrects the estimates around it, fading out over about 0.3 screen widths. Once the samples span 0.4 of the screen on both axes, an affine correction of the whole screen is fitted on them too. It returns `UFEEL_STATUS_INVALID_STATE` without a calibration or a recent estimate. A calibration, a profile load or `ufeel_reset_eye_tracking_drift_correction` removes it.

## Accuracy

[SimulatedFace](../tests/unit/cpp/include/Library/EyeTracking/TestSupport/SimulatedFace.hpp) renders the landmarks of a 3D head 60 cm from a 52 cm screen, with 0.35 px noise and an eye anatomy that differs from the model's assumptions. Mean filtered error after calibration, in screen widths:

| Head after calibration | Before 2.1 | 2.1 |
| --- | --- | --- |
| Unchanged | 0.03 | 0.02 |
| Turned 15° | 0.63, 40% invalid | 0.02 |
| Tilted 10° up or down | 0.65 to 0.74, 50% invalid | 0.02 |
| Rolled 10° | 0.10 to 0.13 | 0.03 |
| Moved 8 cm sideways | 0.08 | 0.02 |
| 15 cm closer or further | 0.30 to 0.48 | 0.03 to 0.05 |

Without the head-movement step, a 15° turn gives 0.05. `EyeTrackingDetectorTest.CompensatesHeadMovementAfterCalibration` keeps these errors below 0.07.
