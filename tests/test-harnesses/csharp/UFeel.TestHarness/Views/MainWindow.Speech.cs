using System.Globalization;
using Avalonia.Interactivity;
using UFeel;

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

    private const int UtteranceLogLength = 12;

    private readonly LinkedList<string> utteranceLog = new();

    private static string VocabularyResult(int count, string[] unknown, string[] unknownWords)
    {
        if (count == 0)
            return "Free dictation";

        if (unknown.Length == count)
            return "No phrase uses only words of the speech model, vocabulary unchanged";

        return unknown.Length == 0
            ? $"{count} phrases"
            : $"{count - unknown.Length} phrases. Words not in the model: {string.Join(", ", unknownWords)}";
    }

    private static string UtteranceLine(SpeechUtterance utterance)
    {
        string words = string.Join(
            " ",
            utterance.Words.Select(word => string.Format(CultureInfo.InvariantCulture, "{0}({1:0.00})", word.Text, word.Confidence)));
        return string.Format(
            CultureInfo.InvariantCulture,
            "#{0} {1} {2} | peak {3:0.000} mean {4:0.000}",
            utterance.Id,
            utterance.IsFinal ? "final  " : "partial",
            words.Length > 0 ? words : utterance.Text,
            utterance.PeakLevel,
            utterance.MeanLevel);
    }

    private void ShowUtterances()
    {
        bool changed = false;
        while (session.TryDequeueSpeechUtterance(out SpeechUtterance? utterance))
        {
            utteranceLog.AddFirst(UtteranceLine(utterance));
            if (utteranceLog.Count > UtteranceLogLength)
                utteranceLog.RemoveLast();

            changed = true;
        }

        if (changed)
            UtteranceLogText.Text = string.Join(Environment.NewLine, utteranceLog);
    }

    private void ClearUtterancesButton_OnClick(object? sender, RoutedEventArgs e)
    {
        session.ClearSpeechUtterances();
        utteranceLog.Clear();
        UtteranceLogText.Text = string.Empty;
    }

    private async void SetVocabulary(string[] phrases)
    {
        ApplyVocabularyButton.IsEnabled = false;
        ClearVocabularyButton.IsEnabled = false;
        try
        {
            (string[] unknown, string[] unknownWords) = await session.ExecuteAsync(processor =>
            {
                string[] rejected = [.. phrases.Where(phrase => !processor.SetSpeechVocabulary([phrase]))];
                if (phrases.Length == 0 || rejected.Length < phrases.Length)
                    _ = processor.SetSpeechVocabulary(phrases);

                string[] missing =
                [
                    .. rejected
                        .SelectMany(phrase => phrase.Split(' ', StringSplitOptions.RemoveEmptyEntries))
                        .Distinct()
                        .Where(word => !processor.IsSpeechWordKnown(word)),
                ];
                return (rejected, missing);
            });

            VocabularyText.Text = VocabularyResult(phrases.Length, unknown, unknownWords);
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
