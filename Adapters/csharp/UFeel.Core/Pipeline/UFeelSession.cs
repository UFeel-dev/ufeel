#nullable enable

using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Threading;
using System.Threading.Tasks;

namespace UFeel
{
    /// <summary>
    /// Owns the processor and runs it on a dedicated thread. After <see cref="Start"/>,
    /// reach the processor only through <see cref="ExecuteAsync{T}"/>.
    /// </summary>
    public sealed class UFeelSession : IDisposable
    {
        private const string FrameUnavailableMessage = "Camera frame unavailable";
        private const string CameraUnavailableMessage = "Camera unavailable, reconnecting";

        private static readonly TimeSpan IdleWait = TimeSpan.FromMilliseconds(20);
        private static readonly TimeSpan FrameRetryWait = TimeSpan.FromMilliseconds(50);
        private static readonly TimeSpan ErrorRetryWait = TimeSpan.FromMilliseconds(500);
        private static readonly TimeSpan MicrophoneCheckInterval = TimeSpan.FromSeconds(1);

        private const int MaxQueuedUtterances = 64;

        private readonly UFeelProcessor processor;
        private readonly IFrameObserver? frameObserver;
        private readonly LatestFrameCapture capture = new();
        private readonly EyeTrackingSmoother smoother = new();
        private readonly ConcurrentQueue<IPendingCommand> commands = new();
        private readonly ConcurrentQueue<SpeechUtterance> utterances = new();
        private readonly AutoResetEvent wake = new(false);
        private readonly Thread thread;

        private readonly object submittedGate = new();

        private readonly FeatureTiming[] timings = new FeatureTiming[DetectionTypes.Each.Length];

        private UFeelSnapshot latest;
        private int supported;
        private FrameData? submitted;
        private long submittedAt;
        private bool externalFrameSet;
        private volatile bool speechEnabled;
        private volatile string? selectedMicrophoneId;
        private volatile string? selectedCameraId;
        private volatile bool stopping;
        private bool disposed;

        private EmotionResult emotions = UFeelSnapshot.Initial.Emotions;
        private EyeTrackingResult eyeTracking = UFeelSnapshot.Initial.EyeTracking;
        private SpeechToTextResult speechToText = UFeelSnapshot.Initial.SpeechToText;
        private HeartRateResult heartRate = UFeelSnapshot.Initial.HeartRate;
        private HandTrackingResult handTracking = UFeelSnapshot.Initial.HandTracking;
        private BodyTrackingResult bodyTracking = UFeelSnapshot.Initial.BodyTracking;
        private FaceRecognitionResult faceRecognition = UFeelSnapshot.Initial.FaceRecognition;
        private DetectionType lastActive;
        private bool frameAvailable;
        private UFeelStatus frameStatus = UFeelStatus.InvalidFrame;
        private long frameCapturedAt;
        private long sequence;
        private bool releaseOnExit;
        private long lastMicrophoneCheck;

        public UFeelSession(
            UFeelProcessor processor,
            FeatureScheduler? scheduler = null,
            FeatureDemand? demand = null,
            IFrameObserver? frameObserver = null)
        {
            this.processor = processor ?? throw new ArgumentNullException(nameof(processor));
            this.frameObserver = frameObserver;
            Scheduler = scheduler ?? FeatureScheduler.CreateDefault();
            Demand = demand ?? FeatureDemand.CreateDefault();
            thread = new Thread(Run) { IsBackground = true, Name = "UFeel session" };

            DetectionType available = processor.SupportedFeatures;
            supported = (int)available;
            foreach (DetectionType feature in DetectionTypes.Each)
            {
                if (!available.Includes(feature))
                    MarkUnsupported(feature);
            }

            latest = Snapshot(0, null);
        }

        /// <summary>Raised on the session thread after each published snapshot.</summary>
        public event Action<UFeelSnapshot>? SnapshotPublished;

        /// <summary>Raised on the session thread when a microphone was added or removed, or the system default changed.</summary>
        public event Action? MicrophonesChanged;

        public FeatureScheduler Scheduler { get; }
        public FeatureDemand Demand { get; }

        public UFeelSnapshot Latest => Volatile.Read(ref latest);

        /// <summary>Gets the features the processor can run.</summary>
        public DetectionType SupportedFeatures => (DetectionType)Volatile.Read(ref supported);

        public bool IsSpeechToTextEnabled => speechEnabled;

        /// <summary>Gets the selected microphone identifier, null while the default microphone is used.</summary>
        public string? SelectedMicrophoneId => selectedMicrophoneId;

        /// <summary>Gets the selected camera identifier, null while the camera of the frame source is used.</summary>
        public string? SelectedCameraId => selectedCameraId;

        public void Start() => thread.Start();

        /// <summary>
        /// With an external frame source, the newest submitted frame is processed and older ones are dropped.
        /// The session keeps the frame: do not reuse its buffer.
        /// </summary>
        public void SubmitFrame(FrameData frame)
        {
            if (frame is null)
                throw new ArgumentNullException(nameof(frame));

            lock (submittedGate)
            {
                submitted = frame;
                submittedAt = Clock.Now;
            }

            Wake();
        }

        /// <summary>Runs on the session thread, between two processing steps.</summary>
        public Task<T> ExecuteAsync<T>(Func<UFeelProcessor, T> command)
        {
            if (command is null)
                throw new ArgumentNullException(nameof(command));

            PendingCommand<T> pending = new(command);
            if (stopping)
            {
                pending.Cancel();
                return pending.Task;
            }

            commands.Enqueue(pending);
            Wake();

            // * dispose may have drained the queue between the check above and the enqueue
            if (stopping)
                CancelPendingCommands();

            return pending.Task;
        }

        public Task ExecuteAsync(Action<UFeelProcessor> command)
        {
            if (command is null)
                throw new ArgumentNullException(nameof(command));

            return ExecuteAsync(p =>
            {
                command(p);
                return true;
            });
        }

        public Task SetSpeechToTextEnabledAsync(bool enabled)
        {
            return ExecuteAsync(p =>
            {
                p.SetSpeechToTextEnabled(enabled);
                if (!SupportedFeatures.Includes(DetectionType.SpeechToText) || speechEnabled == enabled)
                    return;

                speechEnabled = enabled;
                if (enabled)
                {
                    Demand.Pin(DetectionType.SpeechToText);
                }
                else
                {
                    Demand.Unpin(DetectionType.SpeechToText);
                    DiscardSpeechUtterances(p);
                    speechToText = SpeechToTextResult.Unavailable(SpeechToTextStatus.Disabled);
                    Publish(Latest.Message);
                }
            });
        }

        /// <summary>
        /// Takes the oldest utterance event heard while speech-to-text is enabled. The queue keeps the
        /// latest 64 events.
        /// </summary>
        public bool TryDequeueSpeechUtterance([NotNullWhen(true)] out SpeechUtterance? utterance)
        {
            return utterances.TryDequeue(out utterance);
        }

        public void ClearSpeechUtterances()
        {
            while (utterances.TryDequeue(out _))
            {
            }
        }

        /// <summary>False without speech-to-text support.</summary>
        public Task<bool> SetSpeechEndpointerAsync(SpeechEndpointer endpointer)
        {
            return ExecuteAsync(p => p.SetSpeechEndpointer(endpointer));
        }

        public Task<bool> IsSpeechWordKnownAsync(string word)
        {
            return ExecuteAsync(p => p.IsSpeechWordKnown(word));
        }

        /// <summary>The model loads on the session thread, which holds every result for a few seconds.</summary>
        public Task<bool> SetSpeechModelAsync(string modelPath)
        {
            return ExecuteAsync(p =>
            {
                if (!p.SetSpeechModel(modelPath))
                    return false;

                ClearSpeechUtterances();
                speechToText = SpeechToTextResult.Unavailable(
                    speechEnabled ? SpeechToTextStatus.NoSpeech : SpeechToTextStatus.Disabled);
                Publish(Latest.Message);
                return true;
            });
        }

        public Task<IReadOnlyList<MicrophoneDevice>> GetMicrophonesAsync()
        {
            return ExecuteAsync(p => p.GetMicrophones());
        }

        /// <summary>Null selects the default microphone. False when no listed microphone has this id.</summary>
        public Task<bool> SelectMicrophoneAsync(string? id)
        {
            if (string.IsNullOrEmpty(id))
                id = null;

            return ExecuteAsync(p =>
            {
                if (!p.SelectMicrophone(id))
                    return false;

                selectedMicrophoneId = id;
                return true;
            });
        }

        public Task<IReadOnlyList<CameraDevice>> GetCamerasAsync()
        {
            return ExecuteAsync(p => p.GetCameras());
        }

        /// <summary>Null selects the camera of the frame source. False when no listed camera has this id.</summary>
        public Task<bool> SelectCameraAsync(string? id, int width = 0, int height = 0, CameraFormat format = CameraFormat.Any)
        {
            if (string.IsNullOrEmpty(id))
                id = null;

            return ExecuteAsync(p =>
            {
                if (!p.SelectCamera(id, width, height, format))
                    return false;

                selectedCameraId = id;
                capture.Reset();
                return true;
            });
        }

        public void Dispose()
        {
            if (disposed)
                return;

            disposed = true;
            stopping = true;
            wake.Set();

            if (Thread.CurrentThread == thread)
            {
                releaseOnExit = true;
                return;
            }

            if (thread.IsAlive)
                thread.Join();

            Release();
        }

        private void Release()
        {
            CancelPendingCommands();

            try
            {
                if (speechEnabled)
                    processor.SetSpeechToTextEnabled(false);
            }
            finally
            {
                processor.Dispose();
                wake.Dispose();
            }
        }

        private void Wake()
        {
            try
            {
                wake.Set();
            }
            catch (ObjectDisposedException)
            {
            }
        }

        private void Run()
        {
            while (!stopping)
            {
                try
                {
                    RunCommands();
                    DrainSpeechUtterances();
                    CheckMicrophones();
                    Step();
                }
#pragma warning disable CA1031, EPC12
                catch (Exception exception)
                {
                    PublishFailure(exception.Message);
                    wake.WaitOne(ErrorRetryWait);
                }
#pragma warning restore CA1031, EPC12
            }

            if (releaseOnExit)
                Release();
        }

        private void RunCommands()
        {
            while (!stopping && commands.TryDequeue(out IPendingCommand? pending))
                pending.Run(processor);
        }

        private void DrainSpeechUtterances()
        {
            if (!speechEnabled)
                return;

            while (processor.PollSpeechUtterance() is { } utterance)
            {
                utterances.Enqueue(utterance);
                while (utterances.Count > MaxQueuedUtterances)
                    utterances.TryDequeue(out _);
            }
        }

        private void DiscardSpeechUtterances(UFeelProcessor p)
        {
            while (p.PollSpeechUtterance() != null)
            {
            }

            ClearSpeechUtterances();
        }

        private void CheckMicrophones()
        {
            Action? handler = MicrophonesChanged;
            if (handler is null || Clock.Since(lastMicrophoneCheck) < MicrophoneCheckInterval)
                return;

            lastMicrophoneCheck = Clock.Now;
            if (processor.HaveMicrophonesChanged())
                handler();
        }

        private void CancelPendingCommands()
        {
            while (commands.TryDequeue(out IPendingCommand? pending))
                pending.Cancel();
        }

        private void Step()
        {
            DetectionType active = Demand.Active(Clock.Now) & SupportedFeatures;
            bool activeChanged = active != lastActive;
            if (activeChanged)
            {
                ResetInactive(active);
                lastActive = active;
            }

            bool needsFrames = active.Includes(DetectionTypes.Image) || frameObserver is { NeedsFrames: true };
            if (!needsFrames)
                capture.Reset();

            bool wasAvailable = frameAvailable;
            UFeelStatus previousFrameStatus = frameStatus;
            frameAvailable = needsFrames && CaptureFrame();
            if (!needsFrames)
                frameStatus = UFeelStatus.InvalidFrame;

            DetectionType due = Scheduler.GetDue(
                Clock.Now,
                frameAvailable ? active : active & ~DetectionTypes.Image);

            if (due != DetectionType.None)
            {
                UFeelStatus status = Process(due);
                Publish(status is UFeelStatus.Ok or UFeelStatus.UnsupportedFeature
                    ? CurrentFrameMessage(needsFrames)
                    : $"Detection failed ({status}), retrying on the next frame");
                return;
            }

            if (needsFrames && !frameAvailable)
            {
                if (wasAvailable || activeChanged || Latest.Sequence == 0 || frameStatus != previousFrameStatus)
                    Publish(CurrentFrameMessage(needsFrames));

                wake.WaitOne(FrameRetryWait);
                return;
            }

            if (activeChanged)
                Publish(CurrentFrameMessage(needsFrames));

            if (!needsFrames)
                wake.WaitOne(IdleWait);
        }

        private bool CaptureFrame()
        {
            bool external = processor.FrameSource.Kind == FrameSourceKind.External;
            UFeelStatus status = external ? CaptureExternalFrame() : capture.Capture(processor);
            if (status == UFeelStatus.Ok)
            {
                frameStatus = UFeelStatus.Ok;
                if (!external)
                    frameCapturedAt = Clock.Now;

                frameObserver?.OnFrameCaptured(processor);
                return true;
            }

            if (status is not UFeelStatus.InvalidFrame and not UFeelStatus.CameraUnavailable)
                throw new UFeelException(status, "capture a camera frame");

            frameStatus = status;
            emotions = EmotionResult.Unavailable(EmotionStatus.FrameUnavailable);
            eyeTracking = EyeTrackingResult.Unavailable(EyeTrackingStatus.FrameUnavailable);
            handTracking = HandTrackingResult.Unavailable(HandTrackingStatus.FrameUnavailable);
            bodyTracking = BodyTrackingResult.Unavailable(BodyTrackingStatus.FrameUnavailable);
            faceRecognition = FaceRecognitionResult.Unavailable(FaceRecognitionStatus.FrameUnavailable);
            ResetTimings(DetectionTypes.Image);
            smoother.Reset();
            return false;
        }

        private UFeelStatus CaptureExternalFrame()
        {
            FrameData? frame = TakeSubmittedFrame(out long capturedAt);
            if (frame is null && externalFrameSet)
            {
                wake.WaitOne(FrameRetryWait);
                frame = TakeSubmittedFrame(out capturedAt);
            }

            if (frame is null)
                return externalFrameSet ? UFeelStatus.Ok : UFeelStatus.InvalidFrame;

            UFeelStatus status = processor.SetFrame(frame);
            if (status == UFeelStatus.Ok)
            {
                externalFrameSet = true;
                frameCapturedAt = capturedAt;
            }

            return status;
        }

        private FrameData? TakeSubmittedFrame(out long capturedAt)
        {
            lock (submittedGate)
            {
                FrameData? frame = submitted;
                capturedAt = submittedAt;
                submitted = null;
                return frame;
            }
        }

        private UFeelStatus Process(DetectionType due)
        {
            UFeelStatus result = UFeelStatus.Ok;
            foreach (DetectionType feature in DetectionTypes.Each)
            {
                if (!due.Includes(feature))
                    continue;

                long start = Clock.Now;
                UFeelStatus status = processor.UpdateFromCurrentFrame(feature);
                if (status != UFeelStatus.Ok)
                {
                    if (result == UFeelStatus.Ok)
                        result = status;

                    continue;
                }

                timings[DetectionTypes.IndexOf(feature)] = new FeatureTiming(
                    DetectionTypes.Image.Includes(feature) ? frameCapturedAt : start,
                    Clock.Since(start));
                ReadResults(feature);
            }

            return result;
        }

        private void ResetTimings(DetectionType features)
        {
            foreach (DetectionType feature in DetectionTypes.Each)
            {
                if (features.Includes(feature))
                    timings[DetectionTypes.IndexOf(feature)] = default;
            }
        }

        private void ReadResults(DetectionType features)
        {
            if (features.Includes(DetectionType.Emotions))
                emotions = processor.GetEmotions();

            if (features.Includes(DetectionType.EyeTracking))
                eyeTracking = smoother.Smooth(processor.GetEyeTracking());

            if (features.Includes(DetectionType.SpeechToText))
            {
                speechToText = speechEnabled
                    ? processor.GetSpeechToText()
                    : SpeechToTextResult.Unavailable(SpeechToTextStatus.Disabled);
            }

            if (features.Includes(DetectionType.HeartRate))
                heartRate = processor.GetHeartRate();

            if (features.Includes(DetectionType.HandTracking))
                handTracking = processor.GetHandTracking();

            if (features.Includes(DetectionType.BodyTracking))
                bodyTracking = processor.GetBodyTracking();

            if (features.Includes(DetectionType.FaceRecognition))
                faceRecognition = processor.GetFaceRecognition();
        }

        private void ResetInactive(DetectionType active)
        {
            active |= ~SupportedFeatures;
            ResetTimings(~active);

            if (!active.Includes(DetectionType.Emotions))
                emotions = UFeelSnapshot.Initial.Emotions;

            if (!active.Includes(DetectionType.EyeTracking))
            {
                eyeTracking = UFeelSnapshot.Initial.EyeTracking;
                smoother.Reset();
            }

            if (!active.Includes(DetectionType.HeartRate))
                heartRate = UFeelSnapshot.Initial.HeartRate;

            if (!active.Includes(DetectionType.HandTracking))
                handTracking = UFeelSnapshot.Initial.HandTracking;

            if (!active.Includes(DetectionType.BodyTracking))
                bodyTracking = UFeelSnapshot.Initial.BodyTracking;

            if (!active.Includes(DetectionType.FaceRecognition))
                faceRecognition = UFeelSnapshot.Initial.FaceRecognition;
        }

        private void MarkUnsupported(DetectionType feature)
        {
            int remaining = Volatile.Read(ref supported) & ~(int)feature;
            Volatile.Write(ref supported, remaining);

            switch (feature)
            {
                case DetectionType.Emotions:
                    emotions = EmotionResult.Unavailable(EmotionStatus.UnsupportedFeature);
                    break;
                case DetectionType.EyeTracking:
                    eyeTracking = EyeTrackingResult.Unavailable(EyeTrackingStatus.UnsupportedFeature);
                    break;
                case DetectionType.SpeechToText:
                    speechToText = SpeechToTextResult.Unavailable(SpeechToTextStatus.UnsupportedFeature);
                    break;
                case DetectionType.HeartRate:
                    heartRate = HeartRateResult.Unavailable(HeartRateStatus.UnsupportedFeature);
                    break;
                case DetectionType.HandTracking:
                    handTracking = HandTrackingResult.Unavailable(HandTrackingStatus.UnsupportedFeature);
                    break;
                case DetectionType.BodyTracking:
                    bodyTracking = BodyTrackingResult.Unavailable(BodyTrackingStatus.UnsupportedFeature);
                    break;
                case DetectionType.FaceRecognition:
                    faceRecognition = FaceRecognitionResult.Unavailable(FaceRecognitionStatus.UnsupportedFeature);
                    break;
            }
        }

        private string? CurrentFrameMessage(bool needsFrames)
        {
            if (!needsFrames || frameAvailable)
                return null;

            return frameStatus == UFeelStatus.CameraUnavailable ? CameraUnavailableMessage : FrameUnavailableMessage;
        }

        private void Publish(string? message)
        {
            UFeelSnapshot snapshot = Store(message);
            SnapshotPublished?.Invoke(snapshot);
        }

        private void PublishFailure(string message)
        {
            try
            {
                Publish(message);
            }
#pragma warning disable CA1031, EPC12
            catch (Exception exception)
            {
                Store($"{message}. Snapshot handler failed: {exception.Message}");
            }
#pragma warning restore CA1031, EPC12
        }

        private UFeelSnapshot Store(string? message)
        {
            UFeelSnapshot snapshot = Snapshot(++sequence, message);
            Volatile.Write(ref latest, snapshot);
            return snapshot;
        }

        private UFeelSnapshot Snapshot(long number, string? message)
        {
            return new UFeelSnapshot(
                number,
                frameAvailable,
                message,
                emotions,
                eyeTracking,
                speechToText,
                heartRate,
                frameStatus,
                timings[DetectionTypes.IndexOf(DetectionType.Emotions)],
                timings[DetectionTypes.IndexOf(DetectionType.EyeTracking)],
                timings[DetectionTypes.IndexOf(DetectionType.SpeechToText)],
                timings[DetectionTypes.IndexOf(DetectionType.HeartRate)],
                handTracking,
                timings[DetectionTypes.IndexOf(DetectionType.HandTracking)],
                bodyTracking,
                timings[DetectionTypes.IndexOf(DetectionType.BodyTracking)],
                faceRecognition,
                timings[DetectionTypes.IndexOf(DetectionType.FaceRecognition)]);
        }

        private interface IPendingCommand
        {
            public void Run(UFeelProcessor processor);
            public void Cancel();
        }

        private sealed class PendingCommand<T> : IPendingCommand
        {
            private readonly Func<UFeelProcessor, T> command;
            private readonly TaskCompletionSource<T> completion =
                new(TaskCreationOptions.RunContinuationsAsynchronously);

            public PendingCommand(Func<UFeelProcessor, T> command)
            {
                this.command = command;
            }

            public Task<T> Task => completion.Task;

            public void Run(UFeelProcessor processor)
            {
                try
                {
                    completion.TrySetResult(command(processor));
                }
#pragma warning disable CA1031
                catch (Exception exception)
                {
                    completion.TrySetException(exception);
                }
#pragma warning restore CA1031
            }

            public void Cancel() => completion.TrySetCanceled();
        }
    }
}
