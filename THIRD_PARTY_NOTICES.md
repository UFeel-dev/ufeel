# Third-Party Notices

UFEEL native library is licensed under the Apache License 2.0 (see [LICENSE](LICENSE), Copyright 2026 augustin-grosnon).

This file lists the third-party components distributed with or linked by the library, with their licenses. License files are in `licenses/` in a package. In the repository, they are in the submodules and `3rdparty/`, and `build-deps.sh` installs those of the dependencies it builds in `.cache/deps`.

## Libraries

| Component | Version | License | License file |
| --- | --- | --- | --- |
| nlohmann/json | 3.12.0 | MIT | `licenses/json/LICENSE.MIT` |
| cpr (submodule) | 1.15.1 plus 7 commits (master `90a0cf4`) | MIT | `licenses/cpr/LICENSE` |
| curl (in cpr) | 8.22.0 | curl (MIT-style) | `licenses/curl/COPYING` |
| OpenCV (built by `build-deps.sh`) | 4.8.1 | Apache-2.0 | `licenses/opencv4/LICENSE` |
| OpenCV bundled libs | 4.8.1 | See `licenses/opencv4/` (zlib, libpng, libjpeg-turbo, protobuf, flatbuffers, ittnotify, quirc, Intel IPP ICV, SoftFloat) | `licenses/opencv4/` |
| Vosk (official binaries, downloaded by `build-deps.sh`) | 0.3.45 | Apache-2.0 | `licenses/vosk/LICENSE` |
| MinGW-w64 runtime (with Vosk, Windows only) | `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll` from the `vosk-win64` 0.3.45 build | GPL-3.0 with the GCC Runtime Library Exception 3.1 (libstdc++, libgcc), MIT (winpthreads) | `licenses/mingw-w64/` |
| Kaldi (in Vosk) | `vosk` branch, as built into Vosk 0.3.45 | Apache-2.0 | `licenses/kaldi/COPYING` |
| OpenFST (in Vosk) | 1.8.0 | Apache-2.0 | `licenses/openfst/LICENSE` |
| OpenBLAS (in Vosk) | 0.3.20 | BSD-3-Clause | `licenses/openblas/LICENSE` |
| CLAPACK (in Vosk) | 3.2.1 | BSD | `licenses/clapack/COPYING` |
| libf2c (in CLAPACK, in Vosk) | 3.2.1 (via CLAPACK) | HPND (AT&T / Lucent / Bellcore) | `licenses/clapack/libf2c-Notice` |
| TensorFlow Lite (built by `build-deps.sh`) | 2.15.0 | Apache-2.0 | `licenses/tensorflowlite/LICENSE` |
| Abseil (in TFLite) | fetched by TFLite 2.15.0 | Apache-2.0 | `licenses/abseil-cpp/LICENSE` |
| Eigen (in TFLite, `EIGEN_MPL2_ONLY`) | fetched by TFLite 2.15.0 | MPL-2.0 | `licenses/eigen/` |
| FlatBuffers (in TFLite) | 23.5.26 | Apache-2.0 | `licenses/flatbuffers/LICENSE` |
| gemmlowp (in TFLite) | fetched by TFLite 2.15.0 | Apache-2.0 | `licenses/gemmlowp/LICENSE` |
| ruy (in TFLite) | fetched by TFLite 2.15.0 | Apache-2.0 | `licenses/ruy/LICENSE` |
| ml_dtypes (in TFLite) | fetched by TFLite 2.15.0 | Apache-2.0 | `licenses/ml_dtypes/` |
| farmhash (in TFLite) | fetched by TFLite 2.15.0 | MIT | `licenses/farmhash/COPYING` |
| Ooura FFT (fft2d, in TFLite) | 1.0 | Ooura permissive license | `licenses/fft2d/` |
| cpuinfo (in TFLite) | fetched by TFLite 2.15.0 | BSD-2-Clause | `licenses/cpuinfo/LICENSE` |
| pthreadpool (in TFLite) | fetched by TFLite 2.15.0 | BSD-2-Clause | `licenses/pthreadpool/LICENSE` |
| FXdiv (in TFLite) | fetched by TFLite 2.15.0 | MIT | `licenses/FXdiv/LICENSE` |
| XNNPACK (in TFLite) | fetched by TFLite 2.15.0 | BSD-3-Clause | `licenses/xnnpack/LICENSE` |
| FP16 (in XNNPACK) | fetched by TFLite 2.15.0 | MIT | `licenses/FP16/LICENSE` |
| NEON_2_SSE (in TFLite) | fetched by TFLite 2.15.0 | BSD-style (Intel) | `licenses/neon2sse/LICENSE` |
| PortAudio | 19.8 dev, unreleased (master `e813847`) | MIT-style | `licenses/portaudio/LICENSE.txt` |
| libdbus (built by `build-deps.sh`, static, Linux only) | 1.16.6 | AFL-2.1 OR GPL-2.0-or-later (AFL-2.1 used), plus TCL and the pycrypto notice for two files | `licenses/dbus/` |

## Models

| Model | Path | License |
| --- | --- | --- |
| vosk-model-small-de-0.15 | `models/SpeechToText/vosk-model-small-de-0.15/` | Apache-2.0 |
| vosk-model-small-fr-0.22 | `models/SpeechToText/vosk-model-small-fr-0.22/` | Apache-2.0 |
| vosk-model-small-en-us-0.15 | `models/SpeechToText/vosk-model-small-en-us-0.15/` | Apache-2.0 |
| YuNet face detection (`face_detection_yunet_2023mar.onnx`) | `models/Emotions/` | MIT (`models/Emotions/LICENSE.yunet`) |
| MediaPipe face/iris models (`face_detection_short.tflite`, `face_landmark.tflite`, `iris_landmark.tflite`) | `models/EyeTracking/` | Apache-2.0 |
| MediaPipe hand and gesture models (`palm_detection_full.tflite`, `hand_landmark_full.tflite`, `gesture_embedder.tflite`, `canned_gesture_classifier.tflite`) | `models/HandTracking/` | Apache-2.0 |
| MediaPipe pose models (`pose_detector.tflite`, `pose_landmarks_full.tflite`) | `models/BodyTracking/` | Apache-2.0 |
| SFace face recognition (`face_recognition_sface_2021dec_int8.onnx`) | `models/FaceRecognition/` | Apache-2.0 |
| Emotion model (`emotion_model.onnx`, `emotion_model.json`) | `models/Emotions/` | Non-commercial use only (`models/Emotions/LICENSE.emotion_model`) |
