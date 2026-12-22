using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Threading;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow : Window
{
    private readonly EyeTrackingCalibrationProfileStore eyeTrackingProfiles = EyeTrackingCalibrationProfileStore.CreateDefault();
    private readonly EmotionCalibrationProfileStore emotionProfiles = EmotionCalibrationProfileStore.CreateDefault();
    private readonly HarnessPaths paths;
    private readonly FrameBitmapBuffer frameBitmaps;
    private readonly UFeelSession session;
    private readonly Control[] tabs;

    private string idleStatus = string.Empty;
    private bool closing;

    public MainWindow()
    {
        InitializeComponent();
        tabs = [DevicesTab, EmotionsTab, EyeTrackingTab, SpeechTab, HeartRateTab, HandTrackingTab, BodyTrackingTab, FaceRecognitionTab];
        Tabs.SelectionChanged += Tabs_OnSelectionChanged;
        Tabs.SelectedIndex = 0;

        paths = HarnessPaths.FromEnvironment();

        UFeelProcessor processor = new(
            paths.Layout,
            paths.VideoPath is null ? FrameSource.Camera(0) : FrameSource.VideoFile(paths.VideoPath));
        ShowIdleStatus(LoadProfiles(processor));

        FeatureDemand demand = FeatureDemand.CreateDefault();
        demand.Pin(DetectionTypes.All & ~(DetectionType.SpeechToText | DetectionType.FaceRecognition));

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
        HandPointerCanvas.SizeChanged += (_, _) => UpdateHandPointer();
        HeadWeightSlider.ValueChanged += HeadWeightSlider_OnValueChanged;
        KeyDown += MainWindow_OnKeyDown;
        PointerMoved += MainWindow_OnPointerMoved;
        Closed += OnClosed;

        session.Start();
        ShowLibrary();
        ShowDevices();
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

    private void ShowLibrary()
    {
        DetectionType supported = session.SupportedFeatures;
        string[] features =
        [
            .. new (DetectionType Feature, string Name)[]
            {
                (DetectionType.Emotions, "emotions"),
                (DetectionType.EyeTracking, "eye tracking"),
                (DetectionType.HandTracking, "hand tracking"),
                (DetectionType.BodyTracking, "body tracking"),
                (DetectionType.FaceRecognition, "face recognition"),
                (DetectionType.SpeechToText, "speech"),
                (DetectionType.HeartRate, "heart rate"),
            }
            .Where(feature => supported.Includes(feature.Feature))
            .Select(feature => feature.Name),
        ];

        LibraryText.Text = $"UFeel {NativeVersion.Loaded() ?? "?"} | Available features: {(features.Length > 0 ? string.Join(", ", features) : "none")}";
    }

    private void Tabs_OnSelectionChanged(object? sender, SelectionChangedEventArgs e)
    {
        for (int i = 0; i < tabs.Length; i++)
            tabs[i].IsVisible = i == Tabs.SelectedIndex;
        UpdateHandPointer();
    }

    private void MainWindow_OnKeyDown(object? sender, KeyEventArgs e)
    {
        if (e.Key == Key.Escape)
        {
            CancellationTokenSource? running = eyeTrackingCalibrationCancellation ?? emotionCalibrationCancellation;
            running?.Cancel();
            e.Handled = running is not null;
            return;
        }

        if (FocusManager?.GetFocusedElement() is TextBox)
            return;

        int tab = e.Key switch
        {
            >= Key.D1 and <= Key.D8 => e.Key - Key.D1,
            >= Key.NumPad1 and <= Key.NumPad8 => e.Key - Key.NumPad1,
            _ => -1,
        };

        if (tab >= 0)
        {
            Tabs.SelectedIndex = tab;
            e.Handled = true;
        }
        else if (e.Key == Key.D)
        {
            CorrectEyeTrackingDrift();
            e.Handled = true;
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
