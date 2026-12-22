namespace UFeel.Core.Tests;

internal static class TestEnvironment
{
    public static string PackageDirectory { get; } =
        Environment.GetEnvironmentVariable("UFEEL_PACKAGE_DIR") is { Length: > 0 } directory
            ? directory
            : throw new InvalidOperationException("Set UFEEL_PACKAGE_DIR to a built package (./build.sh test-csharp does).");

    public static string RepositoryDirectory { get; } = FindRepository();

    static TestEnvironment()
    {
        _ = Layout;
    }

    public static string FaceImage => Path.Combine(RepositoryDirectory, "tests", "resources", "astronaut.png");

    public static string FaceSequence { get; } = CreateFaceSequence();

    public static string HandSequence { get; } = CreateSequence(
        Path.Combine(RepositoryDirectory, "tests", "resources", "hand.jpg"), "hand");

    private static readonly Lazy<string> MovingFaceSequence = new(CreateMovingFaceSequence);

    public static string Version => File.ReadAllText(Path.Combine(RepositoryDirectory, "VERSION")).Trim();

    public static UFeelPackageLayout Layout => UFeelPackageLayout.FromRoot(PackageDirectory);

    public static UFeelProcessor FaceVideoProcessor(bool withSpeech = false)
    {
        UFeelPackageLayout layout = Layout;
        return new UFeelProcessor(
            layout.ModelDirectory,
            withSpeech ? layout.SpeechModelPath : null,
            FrameSource.VideoFile(FaceSequence));
    }

    public static UFeelProcessor MovingFaceVideoProcessor()
    {
        return new UFeelProcessor(Layout.ModelDirectory, null, FrameSource.VideoFile(MovingFaceSequence.Value));
    }

    public static UFeelProcessor HandVideoProcessor()
    {
        return new UFeelProcessor(Layout.ModelDirectory, null, FrameSource.VideoFile(HandSequence));
    }

    public static UFeelProcessor ExternalProcessor(bool withSpeech = false)
    {
        UFeelPackageLayout layout = Layout;
        return new UFeelProcessor(layout.ModelDirectory, withSpeech ? layout.SpeechModelPath : null, FrameSource.External());
    }

    public static bool Eventually(Func<bool> condition, TimeSpan? timeout = null)
    {
        DateTime deadline = DateTime.UtcNow + (timeout ?? TimeSpan.FromSeconds(15));
        while (DateTime.UtcNow < deadline)
        {
            if (condition())
                return true;

            Thread.Sleep(20);
        }

        return condition();
    }

    private static string CreateFaceSequence() => CreateSequence(FaceImage, "face");

    private static string CreateMovingFaceSequence()
    {
        using UFeelProcessor processor = FaceVideoProcessor();
        processor.UpdateFrame();
        FrameData frame = processor.GetFrame() ?? throw new InvalidOperationException("The face frame is unavailable.");

        byte[] pixels = frame.Data.ToArray();
        string directory = Path.Combine(Path.GetTempPath(), "ufeel-core-tests");
        for (int brightness = 0; brightness < 7; brightness++)
        {
            using FileStream file = File.Create(Path.Combine(directory, $"moving_{brightness:D3}.ppm"));
            file.Write(System.Text.Encoding.ASCII.GetBytes($"P6 {frame.Width} {frame.Height} 255\n"));
            for (int y = 0; y < frame.Height; y++)
            {
                for (int x = 0; x < frame.Width; x++)
                {
                    int pixel = (y * frame.Stride) + (x * frame.Channels);
                    for (int channel = 2; channel >= 0; channel--)
                        file.WriteByte((byte)Math.Min(255, pixels[pixel + channel] + brightness));
                }
            }
        }

        return Path.Combine(directory, "moving_%03d.ppm");
    }

    private static string CreateSequence(string image, string name)
    {
        string directory = Path.Combine(Path.GetTempPath(), "ufeel-core-tests");
        Directory.CreateDirectory(directory);
        string extension = Path.GetExtension(image);
        File.Copy(image, Path.Combine(directory, $"{name}_000{extension}"), overwrite: true);
        return Path.Combine(directory, $"{name}_%03d{extension}");
    }

    private static string FindRepository()
    {
        for (DirectoryInfo? directory = new(AppContext.BaseDirectory); directory != null; directory = directory.Parent)
        {
            if (File.Exists(Path.Combine(directory.FullName, "VERSION")) &&
                Directory.Exists(Path.Combine(directory.FullName, "tests", "resources")))
            {
                return directory.FullName;
            }
        }

        throw new InvalidOperationException("The ufeel repository was not found above the test assembly.");
    }
}
