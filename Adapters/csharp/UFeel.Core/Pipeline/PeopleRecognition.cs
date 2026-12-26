#nullable enable

using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace UFeel
{
    /// <summary>
    /// Recognizes the remembered people and runs UFeel with the calibration of the one who plays.
    /// Somebody without a calibration of their own uses the shared one. Off until <see cref="SetEnabled"/>.
    /// </summary>
    public sealed class PeopleRecognition : IDisposable
    {
        private static readonly TimeSpan RememberInterval = TimeSpan.FromMilliseconds(150);

        private readonly UFeelSession session;
        private readonly PeopleStore store;
        private readonly EyeTrackingCalibrationProfileStore sharedEyeTracking;
        private readonly EmotionCalibrationProfileStore sharedEmotions;

        private readonly ConcurrentDictionary<uint, string> names = new();

        private volatile IReadOnlyList<uint> people = Array.Empty<uint>();
        private volatile TaskCompletionSource<uint>? remembering;
        private volatile string? eyeTrackingPath;
        private volatile string? emotionPath;
        private volatile uint personId;
        private volatile bool enabled;
        private volatile bool rememberingStarted;
        private int changing;

        public PeopleRecognition(
            UFeelSession session,
            PeopleStore store,
            EyeTrackingCalibrationProfileStore sharedEyeTracking,
            EmotionCalibrationProfileStore sharedEmotions)
        {
            this.session = session ?? throw new ArgumentNullException(nameof(session));
            this.store = store ?? throw new ArgumentNullException(nameof(store));
            this.sharedEyeTracking = sharedEyeTracking ?? throw new ArgumentNullException(nameof(sharedEyeTracking));
            this.sharedEmotions = sharedEmotions ?? throw new ArgumentNullException(nameof(sharedEmotions));
        }

        /// <summary>Raised after the calibrations of <see cref="PersonId"/> are loaded.</summary>
        public event Action<uint>? PersonChanged;

        public event Action<Exception>? Failed;

        public bool IsSupported => session.SupportedFeatures.Includes(DetectionType.FaceRecognition);

        public IReadOnlyList<uint> People => people;

        /// <summary>Gets the person whose calibrations are used, 0 for the shared ones.</summary>
        public uint PersonId => personId;

        public ProfileLoadResult EyeTrackingProfile { get; private set; }

        public ProfileLoadResult EmotionProfile { get; private set; }

        public bool IsRemembering => remembering != null;

        public bool IsEnabled => enabled;

        /// <summary>Loads the remembered people and the shared calibrations. Call it before <see cref="UFeelSession.Start"/>.</summary>
        public void Load(UFeelProcessor processor)
        {
            if (processor is null)
                throw new ArgumentNullException(nameof(processor));

            if (IsSupported)
            {
                store.Load(processor);
                people = processor.GetPeople();
                foreach (uint person in people)
                {
                    if (store.Name(person) is string name)
                        names[person] = name;
                }
            }

            LoadCalibrations(processor, 0);
        }

        public void SetEnabled(bool value)
        {
            if (enabled == value)
                return;

            enabled = value;
            if (value)
            {
                session.Demand.Pin(DetectionType.FaceRecognition);
            }
            else
            {
                CancelRemembering();
                session.Demand.Unpin(DetectionType.FaceRecognition);
            }
        }

        /// <summary>Call it regularly, with false while a change of calibration would disturb the player.</summary>
        public void Update(bool canChangePerson)
        {
            if (!canChangePerson || IsRemembering)
                return;

            uint target = Target();
            if (target != personId)
                Report(ChangePersonAsync(target));
        }

        /// <summary>Records the closest face. Returns the person, 0 when cancelled. Ask them first, this is biometric data.</summary>
        public async Task<uint> RememberAsync()
        {
            if (!enabled || !IsSupported)
                throw new InvalidOperationException("Face recognition is off.");

            TaskCompletionSource<uint> completion = new(TaskCreationOptions.RunContinuationsAsynchronously);
            if (Interlocked.CompareExchange(ref remembering, completion, null) != null)
                throw new InvalidOperationException("A face is already being remembered.");

            rememberingStarted = false;
            session.SnapshotPublished += OnSnapshot;
            session.Scheduler.SetOverride(DetectionType.FaceRecognition, RememberInterval);
            try
            {
                await session.ExecuteAsync(processor => processor.BeginRememberingFace());
                uint person = await completion.Task;
                bool saved = await session.ExecuteAsync(processor =>
                {
                    bool known = people.Contains(person);
                    bool cleared = known || store.RemoveProfiles(person);
                    if (cleared && store.Save(processor))
                    {
                        people = processor.GetPeople();
                        return true;
                    }

                    if (!known)
                        processor.ForgetPerson(person);
                    return false;
                });
                if (!saved)
                    throw new IOException($"Cannot write {store.Path}.");

                await ChangePersonAsync(person);
                return person;
            }
            catch (OperationCanceledException)
            {
                await CancelNativeAsync();
                return 0;
            }
            finally
            {
                session.SnapshotPublished -= OnSnapshot;
                session.Scheduler.ClearOverride(DetectionType.FaceRecognition);
                remembering = null;
            }
        }

        public void CancelRemembering() => remembering?.TrySetCanceled();

        /// <summary>Gets the name given to this person, null without one.</summary>
        public string? NameOf(uint person) => names.TryGetValue(person, out string? name) ? name : null;

        /// <summary>An empty name removes it. False for an unknown person or when the file could not be changed.</summary>
        public bool Rename(uint person, string name)
        {
            if (name is null)
                throw new ArgumentNullException(nameof(name));

            if (!people.Contains(person) || !store.SetName(person, name))
                return false;

            if (string.IsNullOrWhiteSpace(name))
                names.TryRemove(person, out _);
            else
                names[person] = name.Trim();

            return true;
        }

        /// <summary>Removes the face, name and calibrations of this person. False when a file could not be changed.</summary>
        public async Task<bool> ForgetAsync(uint person)
        {
            bool removed = await session.ExecuteAsync(processor =>
            {
                processor.ForgetPerson(person);
                people = processor.GetPeople();
                names.TryRemove(person, out _);
                bool saved = people.Count > 0 ? store.Save(processor) : store.Remove();
                return store.RemoveProfiles(person) && saved;
            });
            if (personId == person)
                await ChangePersonAsync(0);

            return removed;
        }

        /// <summary>Removes every face, name and calibration. False when a file could not be removed.</summary>
        public async Task<bool> ForgetEveryoneAsync()
        {
            bool removed = await session.ExecuteAsync(processor =>
            {
                processor.ForgetEveryone();
                people = Array.Empty<uint>();
                names.Clear();
                return store.Remove();
            });
            if (personId != 0)
                await ChangePersonAsync(0);

            return removed;
        }

        /// <summary>Gets where to save a new eye-tracking calibration.</summary>
        public EyeTrackingCalibrationProfileStore RecordEyeTracking()
        {
            eyeTrackingPath = null;
            return EyeTrackingOf(personId);
        }

        /// <summary>Gets where to save a new emotion calibration.</summary>
        public EmotionCalibrationProfileStore RecordEmotions()
        {
            emotionPath = null;
            return EmotionsOf(personId);
        }

        /// <summary>Removes the person's emotion calibration, or the shared one when they have none.</summary>
        public async Task<bool> ResetEmotionsAsync()
        {
            uint person = personId;
            EmotionCalibrationProfileStore own = EmotionsOf(person);
            bool removed = (ProfileStorage.HasFiles(own.Path) ? own : sharedEmotions).Remove();
            await session.ExecuteAsync(processor =>
            {
                emotionPath = null;
                LoadCalibrations(processor, person);
            });
            return removed;
        }

        public void Dispose() => SetEnabled(false);

        private uint Target()
        {
            if (!enabled)
                return 0;

            FaceRecognitionResult result = session.Latest.FaceRecognition;
            return result.Status switch
            {
                FaceRecognitionStatus.Valid when people.Contains(result.PersonId) => result.PersonId,
                FaceRecognitionStatus.Unknown => 0,
                _ => personId,
            };
        }

        private async Task ChangePersonAsync(uint person)
        {
            if (Interlocked.Exchange(ref changing, 1) != 0)
                return;

            try
            {
                await session.ExecuteAsync(processor => LoadCalibrations(processor, person));
                personId = person;
            }
            finally
            {
                Volatile.Write(ref changing, 0);
            }

            PersonChanged?.Invoke(person);
        }

        private void LoadCalibrations(UFeelProcessor processor, uint person)
        {
            EyeTrackingCalibrationProfileStore eyeTracking = EyeTrackingOf(person);
            if (!ProfileStorage.HasFiles(eyeTracking.Path))
                eyeTracking = sharedEyeTracking;

            if (session.SupportedFeatures.Includes(DetectionType.EyeTracking) && eyeTrackingPath != eyeTracking.Path)
            {
                EyeTrackingProfile = eyeTracking.Load(processor);
                if (EyeTrackingProfile != ProfileLoadResult.Loaded && eyeTracking != sharedEyeTracking)
                    EyeTrackingProfile = sharedEyeTracking.Load(processor);

                if (EyeTrackingProfile != ProfileLoadResult.Loaded)
                    processor.ClearEyeTrackingCalibration();

                eyeTrackingPath = eyeTracking.Path;
            }

            EmotionCalibrationProfileStore emotions = EmotionsOf(person);
            if (!ProfileStorage.HasFiles(emotions.Path))
                emotions = sharedEmotions;

            if (session.SupportedFeatures.Includes(DetectionType.Emotions) && emotionPath != emotions.Path)
            {
                EmotionProfile = emotions.Load(processor);
                if (EmotionProfile != ProfileLoadResult.Loaded && emotions != sharedEmotions)
                    EmotionProfile = sharedEmotions.Load(processor);

                if (EmotionProfile != ProfileLoadResult.Loaded)
                    processor.ClearEmotionCalibration();

                emotionPath = emotions.Path;
            }
        }

        private EyeTrackingCalibrationProfileStore EyeTrackingOf(uint person)
        {
            return person == 0 ? sharedEyeTracking : store.EyeTrackingProfile(person);
        }

        private EmotionCalibrationProfileStore EmotionsOf(uint person)
        {
            return person == 0 ? sharedEmotions : store.EmotionProfile(person);
        }

        private void OnSnapshot(UFeelSnapshot snapshot)
        {
            FaceRecognitionResult result = snapshot.FaceRecognition;
            if (result.Status == FaceRecognitionStatus.Remembering)
                rememberingStarted = true;
            else if (rememberingStarted && result.IsValid)
                remembering?.TrySetResult(result.PersonId);
        }

        private async Task CancelNativeAsync()
        {
            try
            {
                await session.ExecuteAsync(processor => processor.CancelRememberingFace());
            }
            catch (Exception exception) when (exception is UFeelException or OperationCanceledException)
            {
            }
        }

        private void Report(Task task)
        {
            task.ContinueWith(
                failed =>
                {
                    if (failed.Exception is { } failure)
                    {
                        Failed?.Invoke(failure.GetBaseException());
                    }
                },
                CancellationToken.None,
                TaskContinuationOptions.OnlyOnFaulted | TaskContinuationOptions.ExecuteSynchronously,
                TaskScheduler.Default);
        }
    }
}
