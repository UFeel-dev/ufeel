using Avalonia.Controls;
using Avalonia.Interactivity;
using UFeel;

namespace UFeelTest;

internal sealed partial class MainWindow
{
    private static readonly (SpeechLanguage Language, string Name)[] SpeechLanguages =
    [
        (SpeechLanguage.French, "French"),
        (SpeechLanguage.English, "English"),
        (SpeechLanguage.German, "German"),
    ];

    private IReadOnlyList<CameraDevice> cameras = [];
    private bool showingCameras;
    private bool showingMicrophones;
    private bool highResolution;
    private SpeechLanguage speechLanguage = SpeechLanguage.French;

    private void ShowDevices()
    {
        if (paths.VideoPath is null)
        {
            HighResolutionButton.IsCheckedChanged += ResolutionButton_OnIsCheckedChanged;
            RefreshCameras();
        }
        else
        {
            CameraList.IsEnabled = false;
            RefreshCamerasButton.IsEnabled = false;
            ResolutionPanel.IsEnabled = false;
            CameraNoteText.Text = $"Playing {Path.GetFileName(paths.VideoPath)}, restart without --video to use a camera.";
            CameraNoteText.IsVisible = true;
        }

        RefreshMicrophones();
        ShowSpeechLanguages();
    }

    private void RefreshCamerasButton_OnClick(object? sender, RoutedEventArgs e) => RefreshCameras();

    private async void RefreshCameras()
    {
        try
        {
            ShowCameras(await session.GetCamerasAsync());
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }

    private void ShowCameras(IReadOnlyList<CameraDevice> listed)
    {
        cameras = listed;
        List<ListBoxItem> items =
        [
            .. listed.Select(camera => new ListBoxItem
            {
                Content = camera.IsInfrared ? $"{camera.Name} (infrared)" : camera.Name,
                Tag = camera,
            }),
        ];

        showingCameras = true;
        CameraList.ItemsSource = items;
        CameraList.SelectedItem = items.Find(item => item.Tag == CurrentCamera());
        showingCameras = false;
    }

    private CameraDevice? CurrentCamera()
    {
        string? id = session.SelectedCameraId;
        return cameras.FirstOrDefault(camera => id is null ? camera.IsDefault : camera.Id == id);
    }

    private async void CameraList_OnSelectionChanged(object? sender, SelectionChangedEventArgs e)
    {
        if (showingCameras || CameraList.SelectedItem is not ListBoxItem { Tag: CameraDevice camera } ||
            camera == CurrentCamera())
        {
            return;
        }

        await SelectCameraAsync(camera.Id, camera.Name);
    }

    private async void ResolutionButton_OnIsCheckedChanged(object? sender, RoutedEventArgs e)
    {
        bool high = HighResolutionButton.IsChecked == true;
        if (high == highResolution)
            return;

        highResolution = high;
        await SelectCameraAsync(session.SelectedCameraId, CurrentCamera()?.Name ?? "default");
    }

    private async Task SelectCameraAsync(string? id, string name)
    {
        (int width, int height, CameraFormat format) = highResolution ? (1280, 720, CameraFormat.Mjpg) : (0, 0, CameraFormat.Any);
        try
        {
            if (!await session.SelectCameraAsync(id, width, height, format))
                ShowIdleStatus($"Camera \"{name}\" is no longer available");
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }

        RefreshCameras();
    }

    private void RefreshMicrophonesButton_OnClick(object? sender, RoutedEventArgs e) => RefreshMicrophones();

    private async void RefreshMicrophones()
    {
        try
        {
            ShowMicrophones(await session.GetMicrophonesAsync());
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }

    private void ShowMicrophones(IReadOnlyList<MicrophoneDevice> microphones)
    {
        List<ListBoxItem> items =
        [
            new() { Content = UFeelText.DefaultMicrophone(microphones) },
            .. microphones.Select(microphone => new ListBoxItem { Content = microphone.Name, Tag = microphone.Id }),
        ];

        showingMicrophones = true;
        MicrophoneList.ItemsSource = items;
        MicrophoneList.SelectedItem =
            items.Find(item => item.Tag is string id && id == session.SelectedMicrophoneId) ?? items[0];
        showingMicrophones = false;
    }

    private async void MicrophoneList_OnSelectionChanged(object? sender, SelectionChangedEventArgs e)
    {
        if (showingMicrophones || MicrophoneList.SelectedItem is not ListBoxItem item)
            return;

        string? id = item.Tag as string;
        if (id == session.SelectedMicrophoneId)
            return;

        try
        {
            if (!await session.SelectMicrophoneAsync(id))
            {
                ShowIdleStatus($"Microphone \"{item.Content}\" is no longer available");
                RefreshMicrophones();
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }
    }

    private void ShowSpeechLanguages()
    {
        foreach ((SpeechLanguage language, string name) in SpeechLanguages)
        {
            if (paths.Layout.SpeechModelPathFor(language) is null)
                continue;

            RadioButton button = new()
            {
                Content = name,
                GroupName = "SpeechLanguage",
                Tag = language,
                IsChecked = language == speechLanguage,
            };
            button.IsCheckedChanged += SpeechLanguageButton_OnIsCheckedChanged;
            SpeechLanguagePanel.Children.Add(button);
        }

        bool supported = session.SupportedFeatures.Includes(DetectionType.SpeechToText);
        SpeechLanguagePanel.IsEnabled = supported;
        SpeechModelText.Text = supported
            ? $"Model: {Path.GetFileName(paths.Layout.SpeechModelPath)}"
            : "The package has no French speech model, speech is off.";
    }

    private async void SpeechLanguageButton_OnIsCheckedChanged(object? sender, RoutedEventArgs e)
    {
        if (sender is not RadioButton { IsChecked: true, Tag: SpeechLanguage language } || language == speechLanguage)
            return;

        string? modelPath = paths.Layout.SpeechModelPathFor(language);
        if (modelPath is null)
            return;

        SpeechLanguagePanel.IsEnabled = false;
        SpeechModelText.Text = $"Loading {Path.GetFileName(modelPath)}...";
        try
        {
            if (await session.SetSpeechModelAsync(modelPath))
            {
                speechLanguage = language;
                VocabularyText.Text = "Free dictation, the model change cleared the vocabulary";
            }
            else
            {
                ShowIdleStatus($"Cannot load the speech model {modelPath}");
            }
        }
        catch (OperationCanceledException)
        {
        }
        catch (Exception exception)
        {
            ShowIdleStatus(exception.Message);
        }

        if (closing)
            return;

        foreach (RadioButton button in SpeechLanguagePanel.Children.OfType<RadioButton>())
            button.IsChecked = button.Tag is SpeechLanguage shown && shown == speechLanguage;

        SpeechModelText.Text = $"Model: {Path.GetFileName(paths.Layout.SpeechModelPathFor(speechLanguage))}";
        SpeechLanguagePanel.IsEnabled = true;
    }
}
