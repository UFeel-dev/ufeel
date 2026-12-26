# UFeel.Core (C# adapter)

Engine-agnostic C# binding for `libufeel_wrapper`. Limited to C# 9 / netstandard2.1, so it compiles as-is in Unity 6 and Godot .NET.

## Install

`./build.sh all --adapter csharp` packages this folder as `package/release/adapters/csharp/UFeel.Core`, the compiled assembly as `package/release/adapters/csharp/lib/UFeel.Core.dll`, and the package of the platform in `package/release/adapters/csharp/linux` or `windows`. The release archive `ufeel-v<VERSION>-adapter-csharp-x86_64.zip` holds `adapters/csharp/` with every platform.

- **Unity:** copy this folder into a package. `UFeel.Core.asmdef` defines the assembly.
- **Other .NET hosts:** compile the folder, reference `lib/UFeel.Core.dll`, or reference `UFeel.Core.csproj` from the ufeel repo.
- `UFeelPackageLayout.FromRelease(adapterDirectory)` uses the package of the platform (`linux/` or `windows/`) in that folder. `FromRoot(packageDirectory)` takes one package. Both load the package library by its full path, so its dependencies are found next to it. Create the layout before any other UFeel call. A package without the library, such as models moved apart from a Unity plugin, needs the library loadable by name.

## Use

```csharp
var layout = UFeelPackageLayout.FromRelease(releaseDirectory); // French speech model by default, loads the library
UFeelLog.SetHandler((level, message) => Console.WriteLine($"{level}: {message}")); // any thread, null: stderr
var processor = new UFeelProcessor(layout); // camera 0, throws with the reason
// or FrameSource.Camera(1), FrameSource.VideoFile("demo.avi"), FrameSource.External() with session.SubmitFrame(frame)
var eyeTrackingProfiles = EyeTrackingCalibrationProfileStore.CreateDefault();
var emotionProfiles = EmotionCalibrationProfileStore.CreateDefault();
eyeTrackingProfiles.Load(processor); // before Start()
emotionProfiles.Load(processor); // Invalid after a model update

var session = new UFeelSession(processor); // owns and disposes the processor
session.Start();

session.Demand.Request(DetectionType.Emotions); // each frame you read it (or Demand.Pin once)
EmotionType? dominant = session.Latest.Emotions.Dominant;
Affect? affect = session.Latest.Emotions.Affect; // Valence and Arousal, -1..1
bool cameraLost = session.Latest.FrameStatus == UFeelStatus.CameraUnavailable; // reopened every second
TimeSpan latency = Clock.Since(session.Latest.EmotionsTiming.CapturedAt); // also ProcessingTime

IReadOnlyList<CameraDevice> cameras = await session.GetCamerasAsync(); // Id, Name, IsInfrared
await session.SelectCameraAsync(cameras[0].Id, 1280, 720, CameraFormat.Mjpg); // null: camera of the frame source
IReadOnlyList<MicrophoneDevice> microphones = await session.GetMicrophonesAsync();
await session.SelectMicrophoneAsync(microphones[0].Id); // null: default microphone
session.MicrophonesChanged += RefreshMicrophoneList; // plugged, unplugged or new system default
await session.ExecuteAsync(p => p.SetSpeechVocabulary(new[] { "ouvre la porte", "allume la lumière" })); // false: no known word
await session.ExecuteAsync(p => p.SetSpeechClearDelay(TimeSpan.FromSeconds(1)));
await session.SetSpeechModelAsync(layout.SpeechModelPathFor(SpeechLanguage.English)!); // false: cannot load, clears the vocabulary
await session.SetSpeechToTextEnabledAsync(true);
await session.SetSpeechEndpointerAsync(new SpeechEndpointer(SpeechEndpointerMode.Fast, 0.25f)); // utterance ends after 0.25 s of silence
bool known = await session.IsSpeechWordKnownAsync("porte");
while (session.TryDequeueSpeechUtterance(out SpeechUtterance? utterance)) // each frame: partials, then one final per Id
    Handle(utterance.IsFinal, utterance.Words); // SpeechWord: Text, Confidence, IsUnknown
await session.ExecuteAsync(p => p.SetHeartRatePairingCode("4821")); // code entered in the watch app
await new EyeTrackingCalibration(session, eyeTrackingPresenter, eyeTrackingProfiles).RunAsync(token);
await new EmotionCalibration(session, emotionPresenter, emotionProfiles).RunAsync(token); // about one minute
await session.ExecuteAsync(p => p.ClearEmotionCalibration()); // back to the general model
bool profileRemoved = emotionProfiles.Remove(); // false when a profile file could not be deleted

var people = new PeopleRecognition(session, PeopleStore.CreateDefault(), eyeTrackingProfiles, emotionProfiles);
people.Load(processor); // before Start(), replaces the two Load() calls above
people.SetEnabled(true); // off by default
people.Update(canChangePerson: !isPlaying); // each frame, loads the calibrations of the recognized person
uint person = await people.RememberAsync(); // ask them first, 0 when cancelled
bool renamed = people.Rename(person, "Zoé"); // NameOf(person) reads it, null without a name
bool forgotten = await people.ForgetAsync(person); // false when a file could not be changed

session.Dispose();
```

## Components

| Type | Role |
| --- | --- |
| `UFeelProcessor` | Owns the native handle. Not thread-safe. Fails at creation when `NativeVersion` finds an incompatible library. |
| `FrameSource` | Camera, video file (played at its frame rate) or frames the host submits. |
| `UFeelSession` | Background thread running the processor. Publishes `Latest` (immutable, lock-free) and runs commands through `ExecuteAsync`. |
| `FeatureDemand` | Selects the features that run: pinned, or requested within the last 2 s. |
| `FeatureScheduler` | Per-feature intervals. Hand and body tracking run on every frame, and emotions, eye tracking and face recognition share it. `Mode` set to `PerformanceMode.Light` runs the costly ones about half as often, for games that need the processor. |
| `EyeTrackingCalibration` | Guided eye-tracking calibration through an `IEyeTrackingCalibrationPresenter`. |
| `EmotionCalibration` | Guided per-player emotion calibration through an `IEmotionCalibrationPresenter`. |
| `EyeTrackingCalibrationProfileStore`, `EmotionCalibrationProfileStore` | Calibration profile files, shared by every host by default. |
| `PeopleRecognition`, `PeopleStore` | Remembered people, each with their own calibrations. See [face recognition](https://github.com/UFeel-dev/ufeel/blob/main/docs/face-recognition.md). |
| `RuleSet` | Condition to action rules, evaluated on the host's main thread. |
| `UFeelText` | Display strings for results. |

## Rules

- After `session.Start()`, reach the processor only through `session.ExecuteAsync`.
- Keep to C# 9 / netstandard2.1 (which can be checked with `dotnet build UFeel.Core.csproj`).
