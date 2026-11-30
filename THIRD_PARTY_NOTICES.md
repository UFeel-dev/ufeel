# Third-Party Notices

UFEEL native library is licensed under the Apache License 2.0 (see [LICENSE](LICENSE), Copyright 2026 augustin-grosnon).

This file lists the third-party components distributed with or linked by the library, with their licenses.

## Libraries

| Component | Version | License | License file |
| --- | --- | --- | --- |
| nlohmann/json | 3.12.0 | MIT | `3rdparty/json/share/licenses/json/LICENSE.MIT` |
| cpr (submodule) | 1.15.1 | MIT | `3rdparty/cpr/LICENSE` |
| OpenCV | 4.8.1 | Apache-2.0 | `3rdparty/opencv/share/licenses/opencv4/LICENSE` |
| OpenCV bundled libs | 4.8.1 | See `3rdparty/opencv/share/licenses/opencv4/` (zlib, libpng, libjpeg-turbo, libtiff, OpenEXR, protobuf, flatbuffers, ittnotify, quirc, and others) | `3rdparty/opencv/share/licenses/opencv4/` |
| Vosk | 0.3.75 | Apache-2.0 | `3rdparty/vosk/share/licenses/vosk/LICENSE` |
| Kaldi (in Vosk) | 5.5.1095 | Apache-2.0 | `3rdparty/vosk/share/licenses/kaldi/COPYING` |
| OpenFST (in Vosk) | 1.8.0 | Apache-2.0 | `3rdparty/vosk/share/licenses/openfst/LICENSE` |
| OpenBLAS (in Vosk) | 0.3.20 | BSD-3-Clause | `3rdparty/vosk/share/licenses/openblas/LICENSE` |
| CLAPACK (in Vosk) | 3.2.1 | BSD | `3rdparty/vosk/share/licenses/clapack/COPYING` |
| libf2c (in CLAPACK, in Vosk) | 3.2.1 (via CLAPACK) | HPND (AT&T / Lucent / Bellcore) | `3rdparty/vosk/share/licenses/clapack/libf2c-Notice` |
| TensorFlow Lite | 2.15.0 | Apache-2.0 | `3rdparty/tensorflowlite/share/licenses/tensorflowlite/LICENSE` |
| FlatBuffers (in TFLite) | 23.5.26 (TFLite headers) | Apache-2.0 | `3rdparty/opencv/share/licenses/opencv4/flatbuffers-LICENSE.txt` and TFLite headers |
| pthreadpool (in TFLite) | prebuilt, from the LibTorch 2.10.0 distribution | BSD-2-Clause | `3rdparty/tensorflowlite/share/licenses/pthreadpool/LICENSE` |
| PortAudio | 19.8 dev, unreleased (master `e813847`) | MIT-style | `3rdparty/portaudio/LICENSE.txt` |

## Models

| Model | Path | License |
| --- | --- | --- |
| vosk-model-small-de-0.15 | `models/SpeechToText/vosk-model-small-de-0.15/` | Apache-2.0 |
| vosk-model-small-fr-0.22 | `models/SpeechToText/vosk-model-small-fr-0.22/` | Apache-2.0 |
| vosk-model-small-en-us-0.15 | `models/SpeechToText/vosk-model-small-en-us-0.15/` | Apache-2.0 |
| YuNet face detection (`face_detection_yunet_2023mar.onnx`) | `models/Emotions/` | Apache-2.0 |
| MediaPipe face/iris models (`face_detection_short.tflite`, `face_landmark.tflite`, `iris_landmark.tflite`) | `models/EyeTracking/` | Apache-2.0 |
| Emotion model (`emotion_model.onnx`, `emotion_model.json`) | `models/Emotions/` | MIT (`models/Emotions/LICENSE.emotion_model`) |
