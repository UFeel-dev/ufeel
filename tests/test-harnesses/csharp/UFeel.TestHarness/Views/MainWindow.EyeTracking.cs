using System.Globalization;
using Avalonia;
using Avalonia.Controls.Primitives;
using Avalonia.Input;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow : IEyeTrackingCalibrationPresenter
{
    private CancellationTokenSource? eyeTrackingCalibrationCancellation;
    private float eyeTrackingCalibrationTargetX = 0.5F;
    private float eyeTrackingCalibrationTargetY = 0.5F;
    private Point pointer;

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

    private void MainWindow_OnPointerMoved(object? sender, PointerEventArgs e)
    {
        pointer = e.GetPosition(EyeTrackingCanvas);
    }

    private async void CorrectEyeTrackingDrift()
    {
        double width = EyeTrackingCanvas.Bounds.Width;
        double height = EyeTrackingCanvas.Bounds.Height;
        if (!lastEyeTracking.IsValid || width <= 0 || height <= 0)
            return;

        float x = (float)Math.Clamp(pointer.X / width, 0.0, 1.0);
        float y = (float)Math.Clamp(pointer.Y / height, 0.0, 1.0);
        try
        {
            bool corrected = await session.ExecuteAsync(processor => processor.CorrectEyeTrackingDrift(x, y));
            ShowIdleStatus(corrected ? "Eye-tracking drift corrected toward the pointer" : "No recent eye-tracking estimate to correct");
        }
        catch (Exception exception) when (!closing)
        {
            ShowIdleStatus(exception.Message);
        }
        catch (Exception) when (closing)
        {
        }
    }

    private async void ResetDriftButton_OnClick(object? sender, RoutedEventArgs e)
    {
        try
        {
            await session.ExecuteAsync(processor => processor.ResetEyeTrackingDriftCorrection());
            ShowIdleStatus("Eye-tracking drift correction reset");
        }
        catch (Exception exception) when (!closing)
        {
            ShowIdleStatus(exception.Message);
        }
        catch (Exception) when (closing)
        {
        }
    }

    private async void HeadWeightSlider_OnValueChanged(object? sender, RangeBaseValueChangedEventArgs e)
    {
        float weight = (float)e.NewValue;
        HeadWeightText.Text = string.Format(CultureInfo.InvariantCulture, "Head weight: {0:0.##}", weight);
        try
        {
            await session.ExecuteAsync(processor => processor.SetEyeTrackingHeadWeight(weight));
        }
        catch (Exception exception) when (!closing)
        {
            ShowIdleStatus(exception.Message);
        }
        catch (Exception) when (closing)
        {
        }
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
