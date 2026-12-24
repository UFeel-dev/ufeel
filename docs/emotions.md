# Emotions

> [<- Back to README](../README.md)

UFeel reads the facial expression of one player in each camera frame. It gives a score for each of 7 emotions, and the valence and arousal of the face. The model and its settings are in `models/Emotions/`.

| File | Content |
| --- | --- |
| `emotion_model.onnx` | Classifier, run with OpenCV DNN. It takes a 112x112 RGB face (0-255) and outputs `probs`, one probability per class, `features`, the input of its last layer, and `affect`, the valence and arousal |
| `emotion_model.json` | Classes, input size, output names, valence and arousal, face crop, thresholds, tracker settings and `model_id` (SHA-256 of the ONNX file) |
| `face_detection_yunet_2023mar.onnx` | YuNet face detector |

The classes are `angry`, `disgusted`, `fearful`, `happy`, `neutral`, `sad` and `surprised`.

## Pipeline

1. [FaceDetector](../Library/src/Emotions/Inference/FaceDetector.cpp) runs YuNet on the frame, downscaled to `detector_max_side`. It keeps the largest face, or the person found by [face recognition](face-recognition.md#effect-on-the-other-features).
2. [FaceCrop](../Library/src/Emotions/Inference/FaceCrop.cpp) cuts a square around the face (`scale` times the box, shifted by `shift_y`), turned so the eyes are level, and resizes it to the model input.
3. [InferencePipeline](../Library/src/Emotions/Inference/InferencePipeline.cpp) runs the model.
4. [EmotionTracker](../Library/src/Emotions/Inference/EmotionTracker.cpp) and [AffectTracker](../Library/src/Emotions/Inference/AffectTracker.cpp) smooth the results with a time constant of `smoothing_seconds`, whatever the frame rate. An emotion becomes active above its threshold, and stays active until it falls below `threshold * release_ratio`. A frame without a face reports nothing. The smoothed values survive a short loss and are reset after `face_timeout_seconds`.

## Result

`ufeel_get_emotions_result` fills a `UFeelEmotionsResult`:

| Field | Content |
| --- | --- |
| `emotions` | Active emotions with their smoothed score |
| `scores` | Probability of every class for the processed frame, not smoothed |
| `affect` | Smoothed valence and arousal, and their source |
| `face` | Face box, when `hasFace` is not 0 |
| `status` | See below |

| Status | Meaning |
| --- | --- |
| `FACE_UNAVAILABLE` | No face in the frame |
| `NO_EMOTION` | A face, but no emotion above its threshold |
| `VALID` | At least one active emotion |
| `CALIBRATING` | An emotion calibration is recording the face |

The adapters' `FacePresent` / `facePresent()` is true for the last three.

## Valence and arousal

Valence says how pleasant the expression looks and arousal how activated it looks. Both go from -1 to 1, with 0 as the neutral midpoint. They describe the same face as the emotions, on two continuous axes. They are also given with the `NO_EMOTION` status, when the expression is too weak or too mixed for a single emotion.

`affect.source` tells where they come from:

| Source | Meaning |
| --- | --- |
| `NONE` | Unavailable, without a face, during a calibration, or with a model that declares no `affect` |
| `EMOTIONS` | Average of a fixed position per emotion, weighted by the probabilities. It adds no information to `scores` |
| `MODEL` | Output of a model trained for it, which can separate two intensities of the same emotion. **The shipped model uses this one.** |

### Accuracy of the shipped model

Agreement with human ratings (concordance correlation, 1 is perfect), on faces its valence and arousal were not trained on:

| Test faces | Valence | Arousal |
| --- | --- | --- |
| AffectNet+ photos | 0.60 | 0.50 |
| AFEW-VA film clips | 0.57 | 0.53 |

After an emotion calibration, on 28 CREMA-D actors calibrated on half of their sentences and tested on the others, it is 0.80 for valence and 0.50 for arousal. These ratings are derived from emotion ratings.

### Effect of a calibration

An [emotion calibration](#emotion-calibration) corrects the emotions only. UFeel then compares the average position of the emotions before and after the correction, and adds half of the difference to the valence and arousal of the model. The positions are the `weights` of the JSON:

| | angry | disgusted | fearful | happy | neutral | sad | surprised |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Valence | -0.46 | -0.40 | -0.19 | 0.79 | -0.10 | -0.54 | 0.10 |
| Arousal | 0.82 | 0.38 | 0.81 | 0.13 | -0.05 | -0.32 | 0.54 |

### Use in a game

- Read arousal from the [heart rate](heart-rate.md) first and from the face second. A scared player can keep a still face. On photos, two people agree well on valence (0.82) but much less on arousal (0.55), according to the [AffectNet paper](https://arxiv.org/abs/1708.03985).
- Use valence to tell apart two states with the same heart rate, such as laughing and being scared.
- Compare with the player's own calm level instead of a fixed value. The values rarely come close to -1 or 1, and their spread changes with the model.
- Keep `emotions` for a named expression, such as a player asked to smile.

## Emotion calibration

The general model misses some acted expressions of a given player. A one-minute calibration adapts its last step to that player.

1. `ufeel_begin_emotion_calibration` starts recording. It fails with `UFEEL_STATUS_EMOTION_CALIBRATION_FAILED` when the model has no `features` output or no `model_id`.
2. For each class, the host calls `ufeel_set_emotion_calibration_target` with the emotion the player acts. The first second after each change is ignored. One `features` vector is then kept every 125 ms, up to 80 per emotion. An emotion needs 20.
3. `ufeel_finish_emotion_calibration` fits [EmotionCalibrationModel](../Library/src/Emotions/EmotionCalibrationModel.cpp), a ridge regression from the normalized features to the emotions. It fits on one half of each recording and tests on the other half, which gives the accuracies of the diagnostics and the temperature of the scores. It fails when an emotion is missing or short of samples, or when the mean accuracy is below 50%.
4. The calibrated probabilities then replace those of the model, and every emotion activates at 0.4. A failed or cancelled calibration keeps the previous one. `ufeel_clear_emotion_calibration` returns to the general model.
5. `ufeel_save_emotion_calibration_profile` writes a text profile. `ufeel_load_emotion_calibration_profile` refuses the profile of another model, so players calibrate again after a model update.

The adapters run it with `EmotionCalibration`. The player holds a steady face for 2 s, then acts the 7 emotions for 8 s each, with a tip for each one.

## Updating the model

Models are trained and exported with the emotion training toolkit (`python -m emotion`), which is not public:

```bash
python -m emotion export --checkpoint runs/realtime/best.pt --out <ufeel>/models/Emotions/emotion_model
```

Any exported model loads without code changes, as long as OpenCV 4.8 supports its layers. Run `./build.sh test` afterwards.

The JSON declares valence and arousal in an optional `affect` object. The shipped model uses both forms.

```json
"affect": {"name": "affect", "shape": [1, 2], "order": ["valence", "arousal"], "range": [-1, 1], "weights": {"angry": [-0.46, 0.82], "happy": [0.79, 0.13]}}
```

- `name` reads an ONNX output of the model.
- `weights` gives the position of every class as `[valence, arousal]`. Without `name`, valence and arousal come from them. With `name`, they only adapt the output to an emotion calibration.

Without `affect`, valence and arousal are unavailable.
