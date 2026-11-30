#nullable enable

using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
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

        private static readonly TimeSpan IdleWait = TimeSpan.FromMilliseconds(20);
        private static readonly TimeSpan FrameRetryWait = TimeSpan.FromMilliseconds(50);
        private static readonly TimeSpan ErrorRetryWait = TimeSpan.FromMilliseconds(500);
        private static readonly TimeSpan MicrophoneCheckInterval = TimeSpan.FromSeconds(1);

        private readonly UFeelProcessor processor;
        private readonly IFrameObserver? frameObserver;
        private readonly LatestFrameCapture capture = new();
        private readonly EyeTrackingSmoother smoother = new();
        private readonly ConcurrentQueue<IPendingCommand> commands = new();
        private readonly AutoResetEvent wake = new(false);
        private readonly Thread thread;

        private readonly object submittedGate = new();

        private UFeelSnapshot latest;
        private int supported;
        private FrameData? submitted;
        private bool externalFrameSet;
        private volatile bool speechEnabled;
        private volatile string? selectedMicrophoneId;
        private volatile bool stopping;
        private bool disposed;

        private EmotionResult emotions = UFeelSnapshot.Initial.Emotions;
        private EyeTrackingResult eyeTracking = UFeelSnapshot.Initial.EyeTracking;
        private SpeechToTextResult speechToText = UFeelSnapshot.Initial.SpeechToText;
        private HeartRateResult heartRate = UFeelSnapshot.Initial.HeartRate;
        private DetectionType lastActive;
        private bool frameAvailable;
        private long sequence;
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
                submitted = frame;

            wake.Set();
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
            wake.Set();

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
                if (speechEnabled == enabled)
                    return;

                speechEnabled = enabled;
                if (enabled)
                {
                    Demand.Pin(DetectionType.SpeechToText);
                }
                else
                {
                    Demand.Unpin(DetectionType.SpeechToText);
                    speechToText = SpeechToTextResult.Unavailable(SpeechToTextStatus.Disabled);
                    Publish(Latest.Message);
                }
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

        public void Dispose()
        {
            if (disposed)
                return;

            disposed = true;
            stopping = true;
            wake.Set();

            if (thread.IsAlive)
                thread.Join();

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

        private void Run()
        {
            while (!stopping)
            {
                try
                {
                    RunCommands();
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
        }

        private void RunCommands()
        {
            while (!stopping && commands.TryDequeue(out IPendingCommand pending))
                pending.Run(processor);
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
            while (commands.TryDequeue(out IPendingCommand pending))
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

            bool needsFrames = active.Includes(DetectionTypes.Image) || frameObserver != null;
            if (!needsFrames)
                capture.Reset();

            bool wasAvailable = frameAvailable;
            frameAvailable = needsFrames && CaptureFrame();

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
                if (wasAvailable || activeChanged || Latest.Sequence == 0)
                    Publish(FrameUnavailableMessage);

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
            UFeelStatus status = processor.FrameSource.Kind == FrameSourceKind.External
                ? CaptureExternalFrame()
                : capture.Capture(processor);
            if (status == UFeelStatus.Ok)
            {
                frameObserver?.OnFrameCaptured(processor);
                return true;
            }

            if (status != UFeelStatus.InvalidFrame)
                throw new UFeelException(status, "capture a camera frame");

            emotions = EmotionResult.Unavailable(EmotionStatus.FrameUnavailable);
            eyeTracking = EyeTrackingResult.Unavailable(EyeTrackingStatus.FrameUnavailable);
            smoother.Reset();
            return false;
        }

        private UFeelStatus CaptureExternalFrame()
        {
            FrameData? frame = TakeSubmittedFrame();
            if (frame is null && externalFrameSet)
            {
                wake.WaitOne(FrameRetryWait);
                frame = TakeSubmittedFrame();
            }

            if (frame is null)
                return externalFrameSet ? UFeelStatus.Ok : UFeelStatus.InvalidFrame;

            UFeelStatus status = processor.SetFrame(frame);
            externalFrameSet |= status == UFeelStatus.Ok;
            return status;
        }

        private FrameData? TakeSubmittedFrame()
        {
            lock (submittedGate)
            {
                FrameData? frame = submitted;
                submitted = null;
                return frame;
            }
        }

        private UFeelStatus Process(DetectionType due)
        {
            UFeelStatus status = processor.UpdateFromCurrentFrame(due);
            if (status == UFeelStatus.Ok)
                ReadResults(due);

            return status;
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
        }

        private void ResetInactive(DetectionType active)
        {
            active |= ~SupportedFeatures;

            if (!active.Includes(DetectionType.Emotions))
                emotions = UFeelSnapshot.Initial.Emotions;

            if (!active.Includes(DetectionType.EyeTracking))
            {
                eyeTracking = UFeelSnapshot.Initial.EyeTracking;
                smoother.Reset();
            }

            if (!active.Includes(DetectionType.HeartRate))
                heartRate = UFeelSnapshot.Initial.HeartRate;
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
            }
        }

        private string? CurrentFrameMessage(bool needsFrames)
        {
            return needsFrames && !frameAvailable ? FrameUnavailableMessage : null;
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
                heartRate);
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
