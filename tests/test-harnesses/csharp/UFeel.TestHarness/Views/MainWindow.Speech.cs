using Avalonia.Interactivity;

namespace UFeelTest;

internal sealed partial class MainWindow
{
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

    private void ApplyVocabularyButton_OnClick(object? sender, RoutedEventArgs e)
    {
        string[] phrases = (VocabularyBox.Text ?? string.Empty)
            .Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        SetVocabulary(phrases);
    }

    private void ClearVocabularyButton_OnClick(object? sender, RoutedEventArgs e)
    {
        VocabularyBox.Text = string.Empty;
        SetVocabulary([]);
    }

    private static string VocabularyResult(int count, string[] unknown)
    {
        if (count == 0)
            return "Free dictation";

        if (unknown.Length == count)
            return "No phrase uses only words of the speech model, vocabulary unchanged";

        return unknown.Length == 0
            ? $"{count} phrases"
            : $"{count - unknown.Length} phrases. Not in the model: {string.Join(", ", unknown)}";
    }

    private async void SetVocabulary(string[] phrases)
    {
        ApplyVocabularyButton.IsEnabled = false;
        ClearVocabularyButton.IsEnabled = false;
        try
        {
            string[] unknown = await session.ExecuteAsync(processor =>
            {
                string[] rejected = [.. phrases.Where(phrase => !processor.SetSpeechVocabulary([phrase]))];
                if (phrases.Length == 0 || rejected.Length < phrases.Length)
                    _ = processor.SetSpeechVocabulary(phrases);

                return rejected;
            });

            VocabularyText.Text = VocabularyResult(phrases.Length, unknown);
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
        finally
        {
            ApplyVocabularyButton.IsEnabled = true;
            ClearVocabularyButton.IsEnabled = true;
        }
    }
}
