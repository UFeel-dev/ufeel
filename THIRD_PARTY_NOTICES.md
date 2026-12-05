# Third-Party Notices

UFEEL native library is licensed under the Apache License 2.0 (see [LICENSE](LICENSE), Copyright 2026 augustin-grosnon).

This file lists the third-party components distributed with or linked by the library, with their licenses. License files are in `licenses/` in a package, and under `3rdparty/` in the repository.

## Libraries

| Component | Version | License | License file |
| --- | --- | --- | --- |
| nlohmann/json | 3.12.0 | MIT | `licenses/json/LICENSE.MIT` |
| cpr (submodule) | 1.15.1 | MIT | `licenses/cpr/LICENSE` |
| curl (in cpr) | 8.22.0 | curl (MIT-style) | `licenses/curl/COPYING` |
| OpenCV | 4.8.1 (Windows: official `opencv_world` build) | Apache-2.0 | `licenses/opencv4/LICENSE` |
| OpenCV bundled libs | 4.8.1 | See `licenses/opencv4/` (zlib, libpng, libjpeg-turbo, libtiff, OpenEXR, protobuf, flatbuffers, ittnotify, quirc, and others) | `licenses/opencv4/` |
| Vosk | 0.3.75 (Linux), 0.3.45 (Windows, official `vosk-win64` build) | Apache-2.0 | `licenses/vosk/LICENSE` |
| MinGW-w64 runtime (with Vosk, Windows only) | `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll` from the `vosk-win64` 0.3.45 build | GPL-3.0 with the GCC Runtime Library Exception 3.1 (libstdc++, libgcc), MIT (winpthreads) | `licenses/mingw-w64/` |
| Kaldi (in Vosk) | 5.5.1095 | Apache-2.0 | `licenses/kaldi/COPYING` |
| OpenFST (in Vosk) | 1.8.0 | Apache-2.0 | `licenses/openfst/LICENSE` |
| OpenBLAS (in Vosk) | 0.3.20 | BSD-3-Clause | `licenses/openblas/LICENSE` |
| CLAPACK (in Vosk) | 3.2.1 | BSD | `licenses/clapack/COPYING` |
| libf2c (in CLAPACK, in Vosk) | 3.2.1 (via CLAPACK) | HPND (AT&T / Lucent / Bellcore) | `licenses/clapack/libf2c-Notice` |
| TensorFlow Lite | 2.15.0 | Apache-2.0 | `licenses/tensorflowlite/LICENSE` |
| FlatBuffers (in TFLite) | 23.5.26 (TFLite headers) | Apache-2.0 | `licenses/opencv4/flatbuffers-LICENSE.txt` and TFLite headers |
| pthreadpool (in TFLite) | Linux: prebuilt, from the LibTorch 2.10.0 distribution. Windows: built with TFLite 2.15.0 | BSD-2-Clause | `licenses/pthreadpool/LICENSE` |
| PortAudio | 19.8 dev, unreleased (master `e813847`) | MIT-style | `licenses/portaudio/LICENSE.txt` |
| libdbus (downloaded by `build-deps.sh`, static, Linux only) | 1.16.2 | AFL-2.1 OR GPL-2.0-or-later (AFL-2.1 used), plus TCL and the pycrypto notice for two files | `licenses/dbus/` |

## Models

| Model | Path | License |
| --- | --- | --- |
| vosk-model-small-de-0.15 | `models/SpeechToText/vosk-model-small-de-0.15/` | Apache-2.0 |
| vosk-model-small-fr-0.22 | `models/SpeechToText/vosk-model-small-fr-0.22/` | Apache-2.0 |
| vosk-model-small-en-us-0.15 | `models/SpeechToText/vosk-model-small-en-us-0.15/` | Apache-2.0 |
| YuNet face detection (`face_detection_yunet_2023mar.onnx`) | `models/Emotions/` | Apache-2.0 |
| MediaPipe face/iris models (`face_detection_short.tflite`, `face_landmark.tflite`, `iris_landmark.tflite`) | `models/EyeTracking/` | Apache-2.0 |
| Emotion model (`emotion_model.onnx`, `emotion_model.json`) | `models/Emotions/` | MIT (`models/Emotions/LICENSE.emotion_model`) |
