using System.Globalization;
using System.Text;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private const int MaximumPairingCodeBytes = 16;

    private static string HeartRateVariability(HeartRateResult heartRate)
    {
        return heartRate.VariabilityMilliseconds is float rmssd
            ? string.Format(CultureInfo.InvariantCulture, "Variability (RMSSD): {0:0} ms", rmssd)
            : "Variability: none";
    }

    private void ApplyPairingCodeButton_OnClick(object? sender, RoutedEventArgs e)
    {
        string code = (PairingCodeBox.Text ?? string.Empty).Trim();
        if (code.Contains(':', StringComparison.Ordinal) || Encoding.UTF8.GetByteCount(code) > MaximumPairingCodeBytes)
        {
            PairingCodeText.Text = $"A code has at most {MaximumPairingCodeBytes} bytes and no ':'";
            return;
        }

        SetPairingCode(code);
    }

    private void ClearPairingCodeButton_OnClick(object? sender, RoutedEventArgs e)
    {
        PairingCodeBox.Text = string.Empty;
        SetPairingCode(string.Empty);
    }

    private async void SetPairingCode(string code)
    {
        try
        {
            await session.ExecuteAsync(processor => processor.SetHeartRatePairingCode(code));
            PairingCodeText.Text = code.Length == 0 ? "Every watch is accepted" : $"Only the watch sending code {code} is accepted";
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            PairingCodeText.Text = exception.Message;
        }
    }
}
