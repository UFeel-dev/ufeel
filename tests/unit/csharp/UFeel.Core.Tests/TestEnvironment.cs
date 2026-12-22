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
