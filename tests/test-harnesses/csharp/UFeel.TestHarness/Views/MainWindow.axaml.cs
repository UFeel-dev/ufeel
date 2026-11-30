using Avalonia.Controls;
using Avalonia.Interactivity;
using Avalonia.Threading;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow : Window
{
    private readonly EyeTrackingCalibrationProfileStore eyeTrackingProfiles = EyeTrackingCalibrationProfileStore.CreateDefault();
    private readonly EmotionCalibrationProfileStore emotionProfiles = EmotionCalibrationProfileStore.CreateDefault();
    private readonly FrameBitmapBuffer frameBitmaps;
    private readonly UFeelSession session;

    private string idleStatus = string.Empty;
    private bool closing;

    public MainWindow()
    {
        InitializeComponent();

        HarnessPaths paths = HarnessPaths.FromEnvironment();
        NativeLibraryLoader.Use(paths.LibraryPath);

        UFeelProcessor processor = new(paths.Layout);
        ShowIdleStatus(LoadProfiles(processor));

        FeatureDemand demand = FeatureDemand.CreateDefault();
        demand.Pin(DetectionTypes.All & ~DetectionType.SpeechToText);

        frameBitmaps = new FrameBitmapBuffer(bitmap =>
        {
            if (!closing)
                FrameImage.Source = bitmap;
        });

        session = new UFeelSession(processor, demand: demand, frameObserver: frameBitmaps);
        session.SnapshotPublished += snapshot => Dispatcher.UIThread.Post(() => ShowSnapshot(snapshot));
        session.MicrophonesChanged += () => Dispatcher.UIThread.Post(RefreshMicrophones);

        EyeTrackingCalibrationCanvas.SizeChanged += (_, _) => UpdateEyeTrackingCalibrationMarker();
        EyeTrackingCanvas.SizeChanged += (_, _) => UpdateEyeTrackingMarker();
        KeyDown += MainWindow_OnKeyDown;
        PointerMoved += MainWindow_OnPointerMoved;
        Closed += OnClosed;

        session.Start();
        RefreshMicrophones();
    }

    private string LoadProfiles(UFeelProcessor processor)
    {
        string eyeTracking = LoadProfile(() => eyeTrackingProfiles.Load(processor), "eye-tracking", out _);
        string emotions = LoadProfile(() => emotionProfiles.Load(processor), "emotion", out bool emotionsLoaded);
        ShowEmotionCalibrationState(emotionsLoaded);

        return eyeTracking.Length > 0 && emotions.Length > 0 ? $"{eyeTracking}. {emotions}" : eyeTracking + emotions;
    }

    private static string LoadProfile(Func<ProfileLoadResult> load, string kind, out bool loaded)
    {
        loaded = false;
        try
        {
            ProfileLoadResult result = load();
            loaded = result == ProfileLoadResult.Loaded;
            return result switch
            {
                ProfileLoadResult.Loaded => $"Loaded saved {kind} calibration",
                ProfileLoadResult.Invalid => $"Saved {kind} calibration is invalid, recalibrate to replace it",
                _ => string.Empty,
            };
        }
        catch (Exception exception)
        {
            return $"Could not load {kind} calibration: {exception.Message}";
        }
    }

    private async void SpeechToTextButton_OnClick(object? sender, RoutedEventArgs e)
    {
        bool requested = !session.IsSpeechToTextEnabled;

        try
        {
            await session.SetSpeechToTextEnabledAsync(requested);
            SpeechToTextButton.Content = requested ? "Disable speech" : "Enable speech";
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }

    private void ShowIdleStatus(string status)
    {
        idleStatus = status;
        StatusText.Text = status;
    }

    private void OnClosed(object? sender, EventArgs e)
    {
        closing = true;
        eyeTrackingCalibrationCancellation?.Cancel();
        emotionCalibrationCancellation?.Cancel();

        session.Dispose();

        FrameImage.Source = null;
        frameBitmaps.Dispose();
    }
}
