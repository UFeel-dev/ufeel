namespace UFeel.Core.Tests;

public sealed class UFeelPackageLayoutTests : IDisposable
{
    private readonly string release = Path.Combine(Path.GetTempPath(), $"ufeel-release-{Guid.NewGuid():N}");

    public void Dispose()
    {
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
}
