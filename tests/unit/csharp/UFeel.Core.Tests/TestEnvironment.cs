using System.Runtime.InteropServices;

namespace UFeel.Core.Tests;

internal static class TestEnvironment
{
    public static string PackageDirectory { get; } =
        Environment.GetEnvironmentVariable("UFEEL_PACKAGE_DIR") is { Length: > 0 } directory
            ? directory
            : throw new InvalidOperationException("Set UFEEL_PACKAGE_DIR to a built package (./build.sh test-csharp does).");

    public static string RepositoryDirectory { get; } = FindRepository();

    // Windows does not search PATH for DllImport with SafeDirectories, so the wrapper is loaded by its full path,
    // which also finds the DLLs next to it.
    static TestEnvironment()
    {
        string wrapperPath = Path.Combine(
            PackageDirectory,
            OperatingSystem.IsWindows() ? "ufeel_wrapper.dll" : "libufeel_wrapper.so");
        NativeLibrary.SetDllImportResolver(
            typeof(UFeelProcessor).Assembly,
            (name, _, _) => name == "ufeel_wrapper" ? NativeLibrary.Load(wrapperPath) : IntPtr.Zero);
    }

    public static string FaceImage => Path.Combine(RepositoryDirectory, "tests", "resources", "astronaut.png");

    public static string FaceSequence { get; } = CreateFaceSequence();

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

    private static string CreateFaceSequence()
    {
        string directory = Path.Combine(Path.GetTempPath(), "ufeel-core-tests");
        Directory.CreateDirectory(directory);
        File.Copy(FaceImage, Path.Combine(directory, "face_000.png"), overwrite: true);
        return Path.Combine(directory, "face_%03d.png");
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
