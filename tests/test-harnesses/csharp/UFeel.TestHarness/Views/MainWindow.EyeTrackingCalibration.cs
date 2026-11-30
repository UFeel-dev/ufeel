using Avalonia.Input;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow : IEyeTrackingCalibrationPresenter
{
    private CancellationTokenSource? eyeTrackingCalibrationCancellation;
    private float eyeTrackingCalibrationTargetX = 0.5F;
    private float eyeTrackingCalibrationTargetY = 0.5F;

    private async void CalibrateEyeTrackingButton_OnClick(object? sender, RoutedEventArgs e)
    {
        if (eyeTrackingCalibrationCancellation is not null)
        {
            eyeTrackingCalibrationCancellation.Cancel();
            return;
        }

        using CancellationTokenSource source = new();
        eyeTrackingCalibrationCancellation = source;
        CalibrateEyeTrackingButton.Content = "Cancel calibration";
        CalibrateEmotionsButton.IsEnabled = false;
        ResetEmotionsButton.IsEnabled = false;
        EyeTrackingCalibrationDiagnosticsText.Text = "No eye-tracking calibration yet.";

        try
        {
            EyeTrackingCalibrationResult result =
                await new EyeTrackingCalibration(session, this, eyeTrackingProfiles).RunAsync(source.Token);
            if (closing)
                return;

            if (result.Succeeded)
                EyeTrackingCalibrationDiagnosticsText.Text = "Eye-tracking calibration completed successfully.";
            else if (result.Diagnostics is not null)
                EyeTrackingCalibrationDiagnosticsText.Text = result.Message;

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
            eyeTrackingCalibrationCancellation = null;
            if (!closing)
            {
                CalibrateEyeTrackingButton.Content = "Calibrate eye tracking";
                CalibrateEmotionsButton.IsEnabled = true;
                ResetEmotionsButton.IsEnabled = emotionsCalibrated;
            }
        }
    }

    private void MainWindow_OnKeyDown(object? sender, KeyEventArgs e)
    {
        if (e.Key != Key.Escape)
            return;

        CancellationTokenSource? running = eyeTrackingCalibrationCancellation ?? emotionCalibrationCancellation;
        if (running is null)
            return;

        running.Cancel();
        e.Handled = true;
    }

    void IEyeTrackingCalibrationPresenter.Show()
    {
        EyeTrackingCalibrationOverlay.IsVisible = true;
        UpdateEyeTrackingMarker();
    }

    void IEyeTrackingCalibrationPresenter.Hide()
    {
        EyeTrackingCalibrationOverlay.IsVisible = false;
        UpdateEyeTrackingMarker();
    }

    void IEyeTrackingCalibrationPresenter.ShowTarget(float x, float y)
    {
        eyeTrackingCalibrationTargetX = x;
        eyeTrackingCalibrationTargetY = y;
        UpdateEyeTrackingCalibrationMarker();
    }

    void IEyeTrackingCalibrationPresenter.ShowInstruction(string text) => EyeTrackingCalibrationInstruction.Text = text;

    void IEyeTrackingCalibrationPresenter.ShowStatus(string text) => StatusText.Text = text;

    private void UpdateEyeTrackingCalibrationMarker()
    {
        PlaceMarker(
            EyeTrackingCalibrationCanvas,
            EyeTrackingCalibrationMarker,
            eyeTrackingCalibrationTargetX,
            eyeTrackingCalibrationTargetY);
    }
}
