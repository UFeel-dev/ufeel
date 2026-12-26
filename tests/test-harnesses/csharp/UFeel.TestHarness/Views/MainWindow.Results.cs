using System.Globalization;
using Avalonia.Controls;
using Avalonia.Media.Imaging;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private EyeTrackingResult lastEyeTracking = UFeelSnapshot.Initial.EyeTracking;

    private void ShowSnapshot(UFeelSnapshot snapshot)
    {
        if (closing)
            return;

        if (!EyeTrackingCalibrationOverlay.IsVisible && !EmotionCalibrationBanner.IsVisible)
            StatusText.Text = snapshot.Message ?? idleStatus;

        string emotions = UFeelText.Emotions(snapshot.Emotions);
        if (snapshot.Emotions.IsValid)
            emotions = $"Dominant: {UFeelText.DominantEmotion(snapshot.Emotions)}{Environment.NewLine}{emotions}";
        if (snapshot.Emotions.Affect is not null)
            emotions += Environment.NewLine + UFeelText.Affect(snapshot.Emotions);
        EmotionsText.Text = emotions;

        UpdateFaceOutline(snapshot.Emotions.Face);

        lastEyeTracking = snapshot.EyeTracking;
        DirectionsText.Text = lastEyeTracking.IsTracked
            ? UFeelText.Directions(lastEyeTracking) + Environment.NewLine + UFeelText.Eyes(lastEyeTracking)
            : UFeelText.Directions(lastEyeTracking);
        EyeTrackingText.Text = UFeelText.EyeTracking(lastEyeTracking);
        UpdateEyeTrackingMarker();

        SpeechToTextText.Text = UFeelText.SpeechToText(snapshot.SpeechToText);
        ShowUtterances();
        HeartRateText.Text = $"BPM: {UFeelText.HeartRate(snapshot.HeartRate)}";
        HeartRateVariabilityText.Text = HeartRateVariability(snapshot.HeartRate);
        ShowHandTracking(snapshot.HandTracking);
        ShowBodyTracking(snapshot.BodyTracking);
        ShowFaceRecognition(snapshot.FaceRecognition);

        CameraSourceText.Text = CameraSource();
        TimingsText.Text = string.Join(
            " | ",
            Timing("emotions", snapshot.EmotionsTiming),
            Timing("eye tracking", snapshot.EyeTrackingTiming),
            Timing("hand tracking", snapshot.HandTrackingTiming),
            Timing("body tracking", snapshot.BodyTrackingTiming),
            Timing("face recognition", snapshot.FaceRecognitionTiming),
            Timing("speech", snapshot.SpeechToTextTiming),
            Timing("heart rate", snapshot.HeartRateTiming));
    }

    private static string Timing(string feature, FeatureTiming timing)
    {
        return timing.CapturedAt == 0
            ? $"{feature} -"
            : string.Format(CultureInfo.InvariantCulture, "{0} {1:0} ms", feature, timing.ProcessingTime.TotalMilliseconds);
    }

    private string CameraSource()
    {
        string source = paths.VideoPath is null
            ? CurrentCamera()?.Name ?? "Camera"
            : Path.GetFileName(paths.VideoPath);
        string size = FrameImage.Source is Bitmap frame ? $" | {frame.PixelSize.Width}x{frame.PixelSize.Height}" : string.Empty;
        if (paths.VideoPath is not null)
            return source + size;

        return source + size + (highResolution ? " | High" : " | Default");
    }

    private void UpdateFaceOutline(FaceBox? face)
    {
        FaceOutline.IsVisible = face.HasValue && FrameImage.Source is Bitmap;
        if (!FaceOutline.IsVisible || FrameImage.Source is not Bitmap frame)
            return;

        FaceBox box = face!.Value;
        Canvas.SetLeft(FaceOutline, box.X * frame.Size.Width);
        Canvas.SetTop(FaceOutline, box.Y * frame.Size.Height);
        FaceOutline.Width = box.Width * frame.Size.Width;
        FaceOutline.Height = box.Height * frame.Size.Height;
    }

    private void UpdateEyeTrackingMarker()
    {
        EyeTrackingOverlay.IsVisible = lastEyeTracking.IsValid && !EyeTrackingCalibrationOverlay.IsVisible;
        if (EyeTrackingOverlay.IsVisible)
            PlaceMarker(EyeTrackingCanvas, EyeTrackingMarker, lastEyeTracking.EstimatedX, lastEyeTracking.EstimatedY);
    }

    private static void PlaceMarker(Canvas canvas, Control marker, float x, float y)
    {
        double width = canvas.Bounds.Width;
        double height = canvas.Bounds.Height;
        if (width <= 0 || height <= 0)
            return;

        Canvas.SetLeft(marker, (x * width) - (marker.Width / 2));
        Canvas.SetTop(marker, (y * height) - (marker.Height / 2));
    }
}
