using System.Globalization;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow : IEmotionCalibrationPresenter
{
    private CancellationTokenSource? emotionCalibrationCancellation;
    private bool emotionsCalibrated;

    private async void CalibrateEmotionsButton_OnClick(object? sender, RoutedEventArgs e)
    {
        if (emotionCalibrationCancellation is not null)
        {
            emotionCalibrationCancellation.Cancel();
            return;
        }

        using CancellationTokenSource source = new();
        emotionCalibrationCancellation = source;
        CalibrateEmotionsButton.Content = "Cancel calibration";
        CalibrateEyeTrackingButton.IsEnabled = false;
        ResetEmotionsButton.IsEnabled = false;
        EmotionCalibrationDiagnosticsText.Text = "Emotion calibration running.";

        try
        {
            EmotionCalibrationResult result =
                await new EmotionCalibration(session, this, emotionProfiles).RunAsync(source.Token);
            if (closing)
                return;

            if (result.Succeeded && result.Diagnostics is not null)
            {
                ShowEmotionCalibrationState(true);
                EmotionCalibrationDiagnosticsText.Text = string.Format(
                    CultureInfo.InvariantCulture,
                    "Mean accuracy on the recording: {0:P0}",
                    result.Diagnostics.MeanAccuracy);
            }
            else if (result.Diagnostics is not null)
            {
                EmotionCalibrationDiagnosticsText.Text = result.Message;
            }
            else if (emotionsCalibrated)
            {
                EmotionCalibrationDiagnosticsText.Text = "Personal emotion calibration kept.";
            }
            else
            {
                EmotionCalibrationDiagnosticsText.Text = "No emotion calibration yet.";
            }

            ShowIdleStatus(result.Message);
        }
        catch (Exception exception) when (!closing)
        {
            ShowIdleStatus(exception.Message);
        }
        catch (Exception) when (closing)
        {
        }
        finally
        {
            emotionCalibrationCancellation = null;
            if (!closing)
            {
                CalibrateEmotionsButton.Content = "Calibrate emotions";
                CalibrateEyeTrackingButton.IsEnabled = true;
                ResetEmotionsButton.IsEnabled = emotionsCalibrated;
            }
        }
    }

    private async void ResetEmotionsButton_OnClick(object? sender, RoutedEventArgs e)
    {
        ResetEmotionsButton.IsEnabled = false;
        try
        {
            await session.ExecuteAsync(processor => processor.ClearEmotionCalibration());
            ShowEmotionCalibrationState(false);
            EmotionCalibrationDiagnosticsText.Text = "No emotion calibration yet.";
            ShowIdleStatus(emotionProfiles.Remove()
                ? "Emotion calibration reset: emotions come from the general model"
                : "Emotion calibration reset, but its profile could not be deleted");
        }
        catch (Exception exception) when (!closing)
        {
            ResetEmotionsButton.IsEnabled = emotionsCalibrated;
            ShowIdleStatus(exception.Message);
        }
        catch (Exception) when (closing)
        {
        }
    }

    private void ShowEmotionCalibrationState(bool calibrated)
    {
        emotionsCalibrated = calibrated;
        ResetEmotionsButton.IsEnabled = calibrated && emotionCalibrationCancellation is null
            && eyeTrackingCalibrationCancellation is null;
        EmotionCalibrationStateText.Text = calibrated
            ? "Using your emotion calibration."
            : "Using the general model, calibrate emotions to adapt it to you.";
    }

    void IEmotionCalibrationPresenter.Show() => EmotionCalibrationBanner.IsVisible = true;

    void IEmotionCalibrationPresenter.Hide() => EmotionCalibrationBanner.IsVisible = false;

    void IEmotionCalibrationPresenter.ShowEmotion(EmotionType emotion) => EmotionCalibrationEmotion.Text = emotion.ToString();

    void IEmotionCalibrationPresenter.ShowProgress(float fraction) => EmotionCalibrationProgress.Value = fraction;

    void IEmotionCalibrationPresenter.ShowInstruction(string text) => EmotionCalibrationInstruction.Text = text;

    void IEmotionCalibrationPresenter.ShowStatus(string text) => StatusText.Text = text;
}
