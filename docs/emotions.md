# Emotions

> [<- Back to README](../README.md)

UFeel estimates the facial emotion of the largest face in each camera frame. The model and every deployment parameter live in `models/Emotions/`.

| File | Content |
| --- | --- |
| `emotion_model.onnx` | Classifier, run with OpenCV DNN. Input `[1, 3, S, S]` RGB values 0-255. Outputs, read by the names the JSON gives: `probs`, temperature-scaled probabilities, and `features`, the input of the last layer |
| `emotion_model.json` | Classes, input size, both output names (`output` is required, `features` only for emotion calibration), `model_id` (SHA-256 of the ONNX file), face crop, decision thresholds, tracker settings, test metrics |
| `face_detection_yunet_2023mar.onnx` | YuNet face detector |

## Pipeline

1. [FaceDetector](../Library/src/Emotions/Inference/FaceDetector.cpp) runs YuNet on the frame downscaled to `detector_max_side` and keeps the largest face.
2. [FaceCrop](../Library/src/Emotions/Inference/FaceCrop.cpp) cuts a square around it (`scale` times the box, shifted by `shift_y`), rotated so the eyes are level, with replicated borders, and resizes it to the model input.
3. [InferencePipeline](../Library/src/Emotions/Inference/InferencePipeline.cpp) runs the ONNX model and returns one probability per class.
4. [EmotionTracker](../Library/src/Emotions/Inference/EmotionTracker.cpp) smooths the probabilities over time with a time constant of `smoothing_seconds`, so the result does not depend on the frame rate. An emotion becomes active above its threshold and stays active until it falls below `threshold * release_ratio`. Frames without a face report no emotion. The smoothed state survives short losses and is reset after `face_timeout_seconds`.

`EmotionDetector::process` returns the active emotions with their smoothed scores and a status, which the C API exposes as `UFeelEmotionsResult`: `UFEEL_EMOTIONS_STATUS_FACE_UNAVAILABLE` when no face is found, `UFEEL_EMOTIONS_STATUS_NO_EMOTION` when a face is visible but no emotion passed its threshold, `UFEEL_EMOTIONS_STATUS_VALID` when at least one emotion is active, and `UFEEL_EMOTIONS_STATUS_CALIBRATING` while an emotion calibration records the face. The C# and C++ adapters expose `FacePresent` / `facePresent()`, true for `NO_EMOTION`, `VALID` and `CALIBRATING`. Classes: `angry`, `disgusted`, `fearful`, `happy`, `neutral`, `sad`, `surprised`.

## Emotion calibration

The general model reads acted expressions of a given player poorly: in tests on one player's webcam, fearful, sad and often angry never triggered. A one-minute emotion calibration adapts the last step to that player, without changing the model: in cross-session tests on that player, ufeel showed the acted emotion 71-82% of the time instead of 44-57%.

1. `ufeel_begin_emotion_calibration` starts recording. It fails with `UFEEL_STATUS_EMOTION_CALIBRATION_FAILED` when the model has no `features` output or no `model_id`.
2. For each class, the host calls `ufeel_set_emotion_calibration_target` with the emotion the player acts (case-insensitive class name). [EmotionDetector](../Library/src/Emotions/EmotionDetector.cpp) ignores the first second after each change, then keeps one `features` vector every 125 ms, at most 80 per emotion. An emotion needs 20.
3. `ufeel_finish_emotion_calibration` fits [EmotionCalibrationModel](../Library/src/Emotions/EmotionCalibrationModel.cpp): L2-normalized features, ridge regression (λ = 1) to the centered one-hot emotions, solved in dual form with `cv::solve`. Each recording is split into its first and second half in time: fitting on one half and scoring the other gives each emotion's accuracy, reported in the diagnostics with the weakest emotion, and the temperature of the scores (golden-section search on the held-out negative log-likelihood). The calibration fails when an emotion is missing or short of samples, or when the mean accuracy is below 50%.
4. Once active, the calibrated probabilities `softmax(unit(features) * W / T)` replace the model's, and every emotion activates at 0.4 in [EmotionTracker](../Library/src/Emotions/Inference/EmotionTracker.cpp). Failing or cancelling keeps the previous calibration, `ufeel_clear_emotion_calibration` returns to the general model.
5. `ufeel_save_emotion_calibration_profile` writes a text profile (signature, version, `model_id`, classes, feature size, temperature, threshold, weights) atomically with the same `.tmp`/`.bak` scheme as the eye-tracking profile. `ufeel_load_emotion_calibration_profile` refuses a profile of another model, so players recalibrate after a model update.

The adapters drive it with `EmotionCalibration` (C++ and C#): steady face for 2 s, then neutral, happy, sad, angry, surprised, fearful and disgusted for 8 s each, with an acting tip per emotion. `emotion/player_calibration.py` in the training toolkit implements the same algorithm and `replay --player-calibration` measures it on webcam recordings.

## Updating the model

Models are trained and exported with the emotion training toolkit (`python -m emotion`). Export straight into this folder:

```bash
python -m emotion export --checkpoint runs/realtime/best.pt --out <ufeel>/models/Emotions/emotion_model
```

Any exported backbone loads without code changes, as long as OpenCV 4.8 supports its layers (`export` checks the output against OpenCV and reports the latency). Run the emotion unit tests and the `DataProcessor` integration tests afterwards: they check that the face fixture is still recognized as happy.
