using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private bool recognizing;

    private void ShowFaceRecognition(FaceRecognitionResult result)
    {
        if (!recognizing)
            return;

        FaceRecognitionText.Text = UFeelText.FaceRecognition(result);
        RememberFaceButton.Content = result.Status == FaceRecognitionStatus.Remembering ? "Cancel" : "Remember this face";
    }

    private void RecognizeFacesButton_OnClick(object? sender, RoutedEventArgs e)
    {
        recognizing = !recognizing;
        if (recognizing)
        {
            session.Demand.Pin(DetectionType.FaceRecognition);
        }
        else
        {
            session.Demand.Unpin(DetectionType.FaceRecognition);
            FaceRecognitionText.Text = "Off";
        }

        RecognizeFacesButton.Content = recognizing ? "Stop" : "Start";
        RememberFaceButton.IsEnabled = recognizing;
    }

    private void RememberFaceButton_OnClick(object? sender, RoutedEventArgs e)
    {
        bool remembering = session.Latest.FaceRecognition.Status == FaceRecognitionStatus.Remembering;
        RunOnPeople(remembering ? processor => processor.CancelRememberingFace() : processor => processor.BeginRememberingFace());
    }

    private void ForgetEveryoneButton_OnClick(object? sender, RoutedEventArgs e)
    {
        RunOnPeople(processor => processor.ForgetEveryone());
    }

    private async void RunOnPeople(Action<UFeelProcessor> command)
    {
        try
        {
            await session.ExecuteAsync(command);
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }
}
