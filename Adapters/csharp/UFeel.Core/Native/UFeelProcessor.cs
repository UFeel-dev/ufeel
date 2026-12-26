#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using UFeel.Interop;
using UFeel.Native;

namespace UFeel
{
    /// <summary>Not thread-safe: result buffers are reused between calls (see <see cref="UFeelSession"/>).</summary>
    public sealed class UFeelProcessor : IDisposable
    {
        private readonly EmotionsReader emotions;
        private readonly EyeTrackingReader eyeTracking;
        private readonly SpeechToTextReader speechToText;
        private readonly SpeechUtteranceReader speechUtterances;
        private readonly MicrophonesReader microphones;
        private readonly HeartRateReader heartRate;
        private readonly HandTrackingReader handTracking;
        private readonly BodyTrackingReader bodyTracking;
        private readonly FaceRecognitionReader faceRecognition;
        private readonly CamerasReader cameras;
        private readonly FrameReader frames = new();

        private IntPtr handle;

        public UFeelProcessor(UFeelPackageLayout layout, FrameSource? frameSource = null)
            : this(layout.ModelDirectory, layout.SpeechModelPath, frameSource)
        {
        }

        public UFeelProcessor(string modelDirectory, string? speechModelPath, FrameSource? frameSource = null)
        {
            RequirePath(modelDirectory, nameof(modelDirectory));
            NativeVersion.EnsureCompatible();

            FrameSource = frameSource ?? FrameSource.Camera();
            handle = Create(modelDirectory, speechModelPath, FrameSource);
            if (handle == IntPtr.Zero)
            {
                string reason = Marshal.PtrToStringUTF8(NativeMethods.ufeel_get_create_error()) ?? string.Empty;
                throw new InvalidOperationException($"Failed to create the native UFeel processor: {reason}.");
            }

            try
            {
                emotions = new EmotionsReader();
                eyeTracking = new EyeTrackingReader();
                speechToText = new SpeechToTextReader();
                speechUtterances = new SpeechUtteranceReader();
                microphones = new MicrophonesReader();
                heartRate = new HeartRateReader();
                handTracking = new HandTrackingReader();
                bodyTracking = new BodyTrackingReader();
                faceRecognition = new FaceRecognitionReader();
                cameras = new CamerasReader();
            }
            catch
            {
                Dispose();
                throw;
            }
        }

        public FrameSource FrameSource { get; }

        /// <summary>Gets the features this processor can run: built into the library and, for speech-to-text, created with a speech model.</summary>
        public DetectionType SupportedFeatures
        {
            get
            {
                UFeelException.ThrowIfFailed(
                    (UFeelStatus)NativeMethods.ufeel_get_supported_features(Handle, out int features),
                    "read the supported features");
                return (DetectionType)features & DetectionTypes.All;
            }
        }

        /// <summary>Image features capture a new camera frame first.</summary>
        public UFeelStatus Update(DetectionType detection)
        {
            return (UFeelStatus)NativeMethods.ufeel_update(Handle, (int)detection);
        }

        /// <summary>Image features use the frame from the last <see cref="UpdateFrame"/> without copying it.</summary>
        public UFeelStatus UpdateFromCurrentFrame(DetectionType detection)
        {
            return (UFeelStatus)NativeMethods.ufeel_update_from_current_frame(Handle, (int)detection);
        }

        public UFeelStatus UpdateFromFrame(DetectionType detection, FrameData frame)
        {
            if (frame is null)
                throw new ArgumentNullException(nameof(frame));

            IntPtr processor = Handle;
            GCHandle pinned = GCHandle.Alloc(frame.Buffer, GCHandleType.Pinned);
            try
            {
                NativeFrame nativeFrame = new()
                {
                    Data = pinned.AddrOfPinnedObject(),
                    Width = frame.Width,
                    Height = frame.Height,
                    Channels = frame.Channels,
                    Stride = frame.Stride,
                    DataSize = (ulong)frame.Buffer.Length,
                };

                return (UFeelStatus)NativeMethods.ufeel_update_from_frame(processor, (int)detection, in nativeFrame);
            }
            finally
            {
                pinned.Free();
            }
        }

        /// <summary>Copies the frame into the processor, for <see cref="UpdateFromCurrentFrame"/>.</summary>
        public UFeelStatus SetFrame(FrameData frame)
        {
            if (frame is null)
                throw new ArgumentNullException(nameof(frame));

            GCHandle pinned = GCHandle.Alloc(frame.Buffer, GCHandleType.Pinned);
            try
            {
                NativeFrame nativeFrame = new()
                {
                    Data = pinned.AddrOfPinnedObject(),
                    Width = frame.Width,
                    Height = frame.Height,
                    Channels = frame.Channels,
                    Stride = frame.Stride,
                    DataSize = (ulong)frame.Buffer.Length,
                };

                return (UFeelStatus)NativeMethods.ufeel_set_frame(Handle, in nativeFrame);
            }
            finally
            {
                pinned.Free();
            }
        }

        /// <summary>Returns <see cref="UFeelStatus.InvalidFrame"/> without a camera.</summary>
        public UFeelStatus UpdateFrame()
        {
            return (UFeelStatus)NativeMethods.ufeel_update_frame(Handle);
        }

        /// <summary>The returned buffer is reused by the next call.</summary>
        public FrameData? GetFrame() => frames.Read(Handle);

        public bool TryGetFrameSize(out int width, out int height)
        {
            bool available = FrameReader.TryGetInfo(Handle, out NativeFrame info);
            width = available ? info.Width : 0;
            height = available ? info.Height : 0;
            return available;
        }

        public bool TryCopyFrameBgra(IntPtr destination, int destinationRowBytes, int width, int height)
        {
            return (UFeelStatus)NativeMethods.ufeel_copy_frame_bgra(
                Handle, destination, destinationRowBytes, width, height) == UFeelStatus.Ok;
        }

        public IReadOnlyList<CameraDevice> GetCameras() => cameras.Read(Handle);

        /// <summary>
        /// Opens this camera instead of the current one, null for the camera of the frame source. A width and height of 0 keep the camera's size.
        /// False when no listed camera has this id. Throws <see cref="UFeelException"/> when the frame source is not a camera.
        /// </summary>
        public bool SelectCamera(string? id, int width = 0, int height = 0, CameraFormat format = CameraFormat.Any)
        {
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_select_camera(Handle, id, width, height, (int)format),
                UFeelStatus.InvalidArgument,
                "select the camera");
        }

        public EmotionResult GetEmotions() => emotions.Read(Handle);

        public EyeTrackingResult GetEyeTracking() => eyeTracking.Read(Handle);

        public SpeechToTextResult GetSpeechToText() => speechToText.Read(Handle);

        public HeartRateResult GetHeartRate() => heartRate.Read(Handle);

        public HandTrackingResult GetHandTracking() => handTracking.Read(Handle);

        public BodyTrackingResult GetBodyTracking() => bodyTracking.Read(Handle);

        public FaceRecognitionResult GetFaceRecognition() => faceRecognition.Read(Handle);

        /// <summary>
        /// Records the closest face over the next updates, until the result is valid with the id of the person.
        /// Ask the person first, this is biometric data.
        /// </summary>
        public void BeginRememberingFace()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_begin_remembering_face(Handle),
                "begin remembering a face");
        }

        public void CancelRememberingFace()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_cancel_remembering_face(Handle),
                "cancel remembering a face");
        }

        /// <summary>Empty without face-recognition support.</summary>
        public IReadOnlyList<uint> GetPeople()
        {
            const string operation = "list the remembered people";

            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_people(Handle, null, 0, out int count);
            if (status == UFeelStatus.UnsupportedFeature)
                return Array.Empty<uint>();

            UFeelException.ThrowIfFailed(status, operation);
            uint[] ids = new uint[count];
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_people(Handle, ids, ids.Length, out _), operation);
            return ids;
        }

        /// <summary>False for an unknown person. The people file is unchanged until <see cref="SavePeople"/>.</summary>
        public bool ForgetPerson(uint personId)
        {
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_forget_person(Handle, personId),
                UFeelStatus.InvalidArgument,
                "forget a person");
        }

        /// <summary>The people file is unchanged until <see cref="SavePeople"/>.</summary>
        public void ForgetEveryone()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_forget_everyone(Handle),
                "forget everyone");
        }

        /// <summary>False when the native side could not write the file.</summary>
        public bool SavePeople(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_save_people(Handle, path),
                UFeelStatus.PeopleFileFailed,
                "save the remembered people");
        }

        /// <summary>False when the file is missing, invalid or from another recognition model.</summary>
        public bool LoadPeople(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_load_people(Handle, path),
                UFeelStatus.PeopleFileFailed,
                "load the remembered people");
        }

        /// <summary>Tracks at most 1 or 2 hands (the default).</summary>
        public void SetHandTrackingMaxHands(int count)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_hand_tracking_max_hands(Handle, count),
                "change the number of tracked hands");
        }

        /// <summary>
        /// Sets the part of the mirrored camera view (0..1, origin top-left) that covers the whole screen for the
        /// hand pointer. The default is x 0.15, y 0.1, width 0.7, height 0.6.
        /// </summary>
        public void SetHandTrackingPointerArea(FaceBox area)
        {
            NativeRect rect = new() { X = area.X, Y = area.Y, Width = area.Width, Height = area.Height };
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_hand_tracking_pointer_area(Handle, rect),
                "change the hand pointer area");
        }

        public void SetSpeechToTextEnabled(bool enabled)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_speech_to_text_enabled(Handle, enabled ? 1 : 0),
                "change the speech-to-text state");
        }

        /// <summary>
        /// Restricts recognition to these phrases, lowercase words of the speech model. Empty restores free dictation.
        /// False when no phrase can be recognized: the previous vocabulary stays.
        /// </summary>
        public bool SetSpeechVocabulary(IReadOnlyList<string> phrases)
        {
            if (phrases is null)
                throw new ArgumentNullException(nameof(phrases));

            IntPtr[] native = new IntPtr[phrases.Count];
            try
            {
                for (int i = 0; i < native.Length; i++)
                    native[i] = Utf8(phrases[i] ?? throw new ArgumentException("A phrase is null.", nameof(phrases)));

                UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_set_speech_vocabulary(
                    Handle, native.Length > 0 ? native : null, native.Length);
                return TrueUnless(status, UFeelStatus.InvalidArgument, "set the speech vocabulary");
            }
            finally
            {
                foreach (IntPtr phrase in native)
                    Marshal.FreeHGlobal(phrase);
            }
        }

        /// <summary>
        /// Replaces the speech model without recreating the processor and clears the vocabulary. The
        /// model loads in the calling thread. False, keeping the current model, when it cannot be loaded.
        /// </summary>
        public bool SetSpeechModel(string modelPath)
        {
            RequirePath(modelPath, nameof(modelPath));

            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_set_speech_model(Handle, modelPath),
                UFeelStatus.InvalidArgument,
                "set the speech model");
        }

        /// <summary>Sets how long a recognized text stays in the result after it was heard.</summary>
        public void SetSpeechClearDelay(TimeSpan delay)
        {
            if (delay < TimeSpan.Zero || delay.TotalMilliseconds > int.MaxValue)
                throw new ArgumentOutOfRangeException(nameof(delay));

            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_speech_clear_delay(Handle, (int)delay.TotalMilliseconds),
                "set the speech clear delay");
        }

        /// <summary>Takes the oldest queued utterance event. Null when none is queued or without speech-to-text support.</summary>
        public SpeechUtterance? PollSpeechUtterance() => speechUtterances.Poll(Handle);

        /// <summary>Kept across speech model changes. False without speech-to-text support.</summary>
        public bool SetSpeechEndpointer(SpeechEndpointer endpointer)
        {
            NativeSpeechEndpointer native = new()
            {
                Mode = (int)endpointer.Mode,
                StartMaxSeconds = endpointer.StartMaxSeconds,
                EndSilenceSeconds = endpointer.EndSilenceSeconds,
                MaxSeconds = endpointer.MaxSeconds,
            };

            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_set_speech_endpointer(Handle, in native);
            if (status == UFeelStatus.InvalidArgument)
                throw new ArgumentOutOfRangeException(nameof(endpointer), "The endpointer delays must be positive.");

            return TrueUnless(status, UFeelStatus.UnsupportedFeature, "set the speech endpointer");
        }

        /// <summary>Whether the speech model can recognize this word. False without speech-to-text support.</summary>
        public bool IsSpeechWordKnown(string word)
        {
            if (string.IsNullOrWhiteSpace(word))
                return false;

            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_is_speech_word_known(Handle, word, out int known);
            if (status == UFeelStatus.UnsupportedFeature)
                return false;

            UFeelException.ThrowIfFailed(status, "check a speech word");
            return known != 0;
        }

        /// <summary>
        /// Accepts watch heart-rate packets only with this code, from the first watch that sends it.
        /// Null or empty accepts every packet. At most 16 bytes, without ':'.
        /// </summary>
        public void SetHeartRatePairingCode(string? code)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_heart_rate_pairing_code(Handle, code),
                "set the heart-rate pairing code");
        }

        public void SetEyeTrackingHeadWeight(float weight)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_eye_tracking_head_weight(Handle, weight),
                "set the eye-tracking head weight");
        }

        /// <summary>The player looks at these normalized screen coordinates now. False without a calibration or a recent estimate.</summary>
        public bool CorrectEyeTrackingDrift(float screenX, float screenY)
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_correct_eye_tracking_drift(Handle, screenX, screenY);
            if (status == UFeelStatus.InvalidState)
                return false;

            UFeelException.ThrowIfFailed(status, "correct the eye-tracking drift");
            return true;
        }

        public void ResetEyeTrackingDriftCorrection()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_reset_eye_tracking_drift_correction(Handle),
                "reset the eye-tracking drift correction");
        }

        /// <summary>Restarts a running capture to rescan the devices. Empty without speech-to-text support.</summary>
        public IReadOnlyList<MicrophoneDevice> GetMicrophones() => microphones.Read(Handle);

        /// <summary>Null selects the default microphone. False when no listed microphone has this id.</summary>
        public bool SelectMicrophone(string? id)
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_set_microphone(Handle, id);
            if (status == UFeelStatus.InvalidArgument)
                return false;

            UFeelException.ThrowIfFailed(status, "select the microphone");
            return true;
        }

        /// <summary>True once after a microphone was added or removed, or the system default changed.</summary>
        public bool HaveMicrophonesChanged()
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_get_microphones_changed(Handle, out int changed);
            if (status == UFeelStatus.UnsupportedFeature)
                return false;

            UFeelException.ThrowIfFailed(status, "check the microphones");
            return changed != 0;
        }

        public void BeginEyeTrackingCalibration()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_begin_eye_tracking_calibration(Handle),
                "begin eye-tracking calibration");
        }

        /// <summary>Normalized screen coordinates (0..1).</summary>
        public void SetEyeTrackingCalibrationTarget(float screenX, float screenY)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_eye_tracking_calibration_target(Handle, screenX, screenY),
                "set the eye-tracking calibration target");
        }

        /// <summary>False when the samples were not good enough (see diagnostics).</summary>
        public bool FinishEyeTrackingCalibration()
        {
            UFeelStatus status = (UFeelStatus)NativeMethods.ufeel_finish_eye_tracking_calibration(Handle);
            if (status == UFeelStatus.EyeTrackingCalibrationFailed)
                return false;

            UFeelException.ThrowIfFailed(status, "finish eye-tracking calibration");
            return true;
        }

        public void CancelEyeTrackingCalibration()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_cancel_eye_tracking_calibration(Handle),
                "cancel eye-tracking calibration");
        }

        /// <summary>Removes the active calibration, so there is no screen position until the next one.</summary>
        public void ClearEyeTrackingCalibration()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_clear_eye_tracking_calibration(Handle),
                "clear eye-tracking calibration");
        }

        public EyeTrackingCalibrationProgress GetEyeTrackingCalibrationProgress()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_eye_tracking_calibration_progress(
                    Handle, out NativeEyeTrackingCalibrationProgress progress),
                "retrieve eye-tracking calibration progress");

            return new EyeTrackingCalibrationProgress(
                progress.TargetsWithEnoughSamples,
                progress.TargetCount,
                progress.SamplesForCurrentTarget,
                progress.RequiredSamplesPerTarget);
        }

        public EyeTrackingCalibrationDiagnostics GetEyeTrackingCalibrationDiagnostics()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_eye_tracking_calibration_diagnostics(
                    Handle, out NativeEyeTrackingCalibrationDiagnostics d),
                "retrieve eye-tracking calibration diagnostics");

            return new EyeTrackingCalibrationDiagnostics
            {
                FailureReason = (EyeTrackingCalibrationFailureReason)d.FailureReason,
                InputTargetCount = d.InputTargetCount,
                TargetsWithEnoughRawSamples = d.TargetsWithEnoughRawSamples,
                TargetsWithEnoughRetainedSamples = d.TargetsWithEnoughRetainedSamples,
                ValidTargetCount = d.ValidTargetCount,
                MinimumRetainedSamples = d.MinimumRetainedSamples,
                MaximumRetainedSamples = d.MaximumRetainedSamples,
                HorizontalSpan = d.HorizontalSpan,
                VerticalSpan = d.VerticalSpan,
                MeanCrossValidationError = d.MeanCrossValidationError,
                MaximumCrossValidationError = d.MaximumCrossValidationError,
                CrossValidationTargetsEvaluated = d.CrossValidationTargetsEvaluated,
                MeanErrorExceeded = d.MeanErrorExceeded != 0,
                MaximumErrorExceeded = d.MaximumErrorExceeded != 0,
                RegressionFailures = d.RegressionFailures,
                InvalidTargetCount = d.InvalidTargetCount,
                TargetsWithInsufficientRawSamples = d.TargetsWithInsufficientRawSamples,
                TargetsWithInsufficientRetainedSamples = d.TargetsWithInsufficientRetainedSamples,
            };
        }

        /// <summary>False when the native side could not write the file.</summary>
        public bool SaveEyeTrackingCalibrationProfile(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_save_eye_tracking_calibration_profile(Handle, path),
                UFeelStatus.EyeTrackingProfileFailed,
                "save the eye-tracking calibration profile");
        }

        /// <summary>False when the file is missing or invalid.</summary>
        public bool LoadEyeTrackingCalibrationProfile(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_load_eye_tracking_calibration_profile(Handle, path),
                UFeelStatus.EyeTrackingProfileFailed,
                "load the eye-tracking calibration profile");
        }

        /// <summary>False when the emotion model does not export the features calibration needs.</summary>
        public bool BeginEmotionCalibration()
        {
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_begin_emotion_calibration(Handle),
                UFeelStatus.EmotionCalibrationFailed,
                "begin emotion calibration");
        }

        public void SetEmotionCalibrationTarget(EmotionType emotion)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_set_emotion_calibration_target(Handle, emotion.ToString()),
                "set the emotion calibration target");
        }

        /// <summary>False when the recorded expressions were not good enough (see diagnostics).</summary>
        public bool FinishEmotionCalibration()
        {
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_finish_emotion_calibration(Handle),
                UFeelStatus.EmotionCalibrationFailed,
                "finish emotion calibration");
        }

        public void CancelEmotionCalibration()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_cancel_emotion_calibration(Handle),
                "cancel emotion calibration");
        }

        public void ClearEmotionCalibration()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_clear_emotion_calibration(Handle),
                "clear emotion calibration");
        }

        public EmotionCalibrationProgress GetEmotionCalibrationProgress()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_emotion_calibration_progress(
                    Handle, out NativeEmotionCalibrationProgress progress),
                "retrieve emotion calibration progress");

            return new EmotionCalibrationProgress(
                progress.TargetsWithEnoughSamples,
                progress.TargetCount,
                progress.SamplesForCurrentTarget,
                progress.RequiredSamplesPerTarget);
        }

        public EmotionCalibrationDiagnostics GetEmotionCalibrationDiagnostics()
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_emotion_calibration_diagnostics(
                    Handle, out NativeEmotionCalibrationDiagnostics d),
                "retrieve emotion calibration diagnostics");

            return new EmotionCalibrationDiagnostics
            {
                FailureReason = (EmotionCalibrationFailureReason)d.FailureReason,
                TargetCount = d.TargetCount,
                TargetsWithEnoughSamples = d.TargetsWithEnoughSamples,
                MinimumSamples = d.MinimumSamples,
                MaximumSamples = d.MaximumSamples,
                MeanAccuracy = d.MeanAccuracy,
                WeakestTarget = d.WeakestTarget >= 0 ? d.WeakestTarget : null,
                WeakestTargetAccuracy = d.WeakestTargetAccuracy,
            };
        }

        public bool SaveEmotionCalibrationProfile(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_save_emotion_calibration_profile(Handle, path),
                UFeelStatus.EmotionProfileFailed,
                "save the emotion calibration profile");
        }

        /// <summary>False when the file is missing, invalid or from another emotion model.</summary>
        public bool LoadEmotionCalibrationProfile(string path)
        {
            RequirePath(path, nameof(path));
            return TrueUnless(
                (UFeelStatus)NativeMethods.ufeel_load_emotion_calibration_profile(Handle, path),
                UFeelStatus.EmotionProfileFailed,
                "load the emotion calibration profile");
        }

        ~UFeelProcessor()
        {
            Release();
        }

        public void Dispose()
        {
            Release();
            GC.SuppressFinalize(this);
        }

        private void Release()
        {
            cameras?.Dispose();
            heartRate?.Dispose();
            handTracking?.Dispose();
            bodyTracking?.Dispose();
            faceRecognition?.Dispose();
            microphones?.Dispose();
            speechUtterances?.Dispose();
            speechToText?.Dispose();
            eyeTracking?.Dispose();
            emotions?.Dispose();

            if (handle != IntPtr.Zero)
            {
                NativeMethods.ufeel_destroy(handle);
                handle = IntPtr.Zero;
            }
        }

        private IntPtr Handle
        {
            get
            {
                if (handle == IntPtr.Zero)
                    throw new ObjectDisposedException(nameof(UFeelProcessor));

                return handle;
            }
        }

        private static IntPtr Create(string modelDirectory, string? speechModelPath, FrameSource source)
        {
            IntPtr videoPath = source.VideoPath is null ? IntPtr.Zero : Utf8(source.VideoPath);
            try
            {
                NativeFrameSource native = new()
                {
                    Kind = (int)source.Kind,
                    CameraIndex = source.CameraIndex,
                    VideoPath = videoPath,
                    Loop = source.Loop ? 1 : 0,
                };

                return NativeMethods.ufeel_create(modelDirectory, speechModelPath, in native);
            }
            finally
            {
                Marshal.FreeHGlobal(videoPath);
            }
        }

        private static IntPtr Utf8(string text)
        {
            byte[] bytes = Encoding.UTF8.GetBytes(text);
            IntPtr native = Marshal.AllocHGlobal(bytes.Length + 1);
            Marshal.Copy(bytes, 0, native, bytes.Length);
            Marshal.WriteByte(native, bytes.Length, 0);
            return native;
        }

        private static bool TrueUnless(UFeelStatus status, UFeelStatus failure, string operation)
        {
            if (status == failure)
                return false;

            UFeelException.ThrowIfFailed(status, operation);
            return true;
        }

        private static void RequirePath(string path, string parameterName)
        {
            if (string.IsNullOrWhiteSpace(path))
                throw new ArgumentException("A non-empty path is required.", parameterName);
        }
    }
}
