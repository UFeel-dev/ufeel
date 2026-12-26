# Face recognition

> [<- Back to README](../README.md)

UFeel can remember the face of a person who asks for it, then recognize them in front of the camera. The host uses it to load the calibrations of each player. It is a detection type of its own, so nothing runs until the host asks for it.

| File | Content |
| --- | --- |
| `models/Emotions/face_detection_yunet_2023mar.onnx` | Face detector (YuNet), shared with emotions |
| `models/FaceRecognition/face_recognition_sface_2021dec_int8.onnx` | Turns an aligned face into 128 numbers (SFace) |

## Pipeline

1. [FaceRecognitionDetector](../Library/src/FaceRecognition/FaceRecognitionDetector.cpp) checks up to three faces, the largest first. Faces narrower than 60 pixels are skipped.
2. Each face is aligned on its eyes, nose and mouth, then turned into 128 numbers.
3. [KnownPeople](../Library/src/FaceRecognition/KnownPeople.cpp) compares them with the remembered faces by cosine similarity. A match needs 0.50 or more, and 0.1 more than the next person.
4. Three checks in a row decide who it is. The decision holds until another one is reached, or until nobody is in view for 1.5 s.

Remembering a person averages 10 samples of the closest face, taken 150 ms apart. That face must be at least 80 pixels wide. A face that is already remembered keeps its id and is refined.

## Effect on the other features

While a remembered person is recognized, emotions, eye tracking and body tracking prefer that person over the others in view. With one person in view, or with face recognition off, their results do not change. Hand tracking is not affected.

## Calibrations per person

`PeopleRecognition` in the [C# adapter](../Adapters/csharp/UFeel.Core/README.md) loads the calibrations of the recognized person and saves new ones for them. Someone without their own calibration uses the shared one. The host decides when a change is allowed, so that a calibration never changes in the middle of a round.

The [C++ adapter](../Adapters/cpp/UFeel/README.md) reads the results and stores the people. Switching calibrations is left to the host.

## Privacy

Faces are biometric data. Ask the person before remembering them, and offer a way to forget them.

- No picture is saved. `people-v1.txt`, in `~/.local/share/UFeel/` on Linux or `%LOCALAPPDATA%\UFeel` on Windows, holds an id and 128 numbers per person. Only the current user can read it (on Linux), and it is not encrypted.
- The name and calibrations of a person are in `People/<id>/` next to it. Forgetting the person removes them.
- The id of a forgotten person is not used again, unless everyone is forgotten.

## Limits

- A photo of the person is recognized too.
- Twins, strong side light, a mask or a turned head can cause a miss or a wrong match.
