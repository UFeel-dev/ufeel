namespace UFeel.Core.Tests;

public sealed class UFeelPackageLayoutTests : IDisposable
{
    private readonly string release = Path.Combine(Path.GetTempPath(), $"ufeel-release-{Guid.NewGuid():N}");

    public void Dispose()
    {
        if (Directory.Exists(release))
            Directory.Delete(release, recursive: true);
    }

    [Fact]
    public void FromReleaseUsesThePackageOfThisPlatform()
    {
        foreach (string platform in new[] { "linux", "windows", "macos" })
            Directory.CreateDirectory(Path.Combine(release, platform, "models"));
        string expected = Path.Combine(
            release,
            OperatingSystem.IsWindows() ? "windows" : OperatingSystem.IsMacOS() ? "macos" : "linux");

        UFeelPackageLayout layout = UFeelPackageLayout.FromRelease(release);

        Assert.Equal(expected, layout.RootDirectory);
        Assert.Equal(Path.Combine(expected, "models"), layout.ModelDirectory);
    }

    [Fact]
    public void ThePackageOfTheVersionUnderTestHoldsEverySpeechLanguage()
    {
        UFeelPackageLayout layout = TestEnvironment.Layout;

        Assert.All(Enum.GetValues<SpeechLanguage>(), language => Assert.NotNull(layout.SpeechModelPathFor(language)));
        Assert.Throws<ArgumentOutOfRangeException>(() => layout.SpeechModelPathFor((SpeechLanguage)9));
    }

    [Fact]
    public void AFolderWithoutModelsIsItsOwnModelFolder()
    {
        Directory.CreateDirectory(release);

        UFeelPackageLayout layout = UFeelPackageLayout.FromRoot(release);

        Assert.Equal(layout.RootDirectory, layout.ModelDirectory);
        Assert.Null(layout.SpeechModelPath);
    }

    [Fact]
    public void AMissingPackageIsRejected()
    {
        Directory.CreateDirectory(release);

        Assert.Throws<ArgumentException>(() => UFeelPackageLayout.FromRoot(" "));
        Assert.Throws<ArgumentException>(() => UFeelPackageLayout.FromRelease(" "));
        Assert.Throws<DirectoryNotFoundException>(() => UFeelPackageLayout.FromRoot(Path.Combine(release, "missing")));
    }

    [Fact]
    public void ALibraryThatCannotLoadIsNamed()
    {
        Directory.CreateDirectory(release);
        string library = OperatingSystem.IsWindows() ? "ufeel_wrapper.dll" : "libufeel_wrapper.so";
        File.WriteAllText(Path.Combine(release, library), "not a library");

        DllNotFoundException error = Assert.Throws<DllNotFoundException>(() => UFeelPackageLayout.FromRoot(release));

        Assert.Contains(library, error.Message, StringComparison.Ordinal);
    }
}
