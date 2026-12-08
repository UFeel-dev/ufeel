using UFeel;

namespace UFeelTest;

/// <summary>
/// Package locations, from UFEEL_PACKAGE_PATH (path to libufeel_wrapper.so, set by build.sh), and the
/// optional video file played instead of the camera, from UFEEL_VIDEO_PATH.
/// </summary>
internal sealed record HarnessPaths(UFeelPackageLayout Layout, string? VideoPath)
{
    public static HarnessPaths FromEnvironment()
    {
        string? libraryPath = Environment.GetEnvironmentVariable("UFEEL_PACKAGE_PATH");
        if (string.IsNullOrWhiteSpace(libraryPath))
            throw new InvalidOperationException("UFEEL_PACKAGE_PATH is not set.");

        string packageDirectory = Path.GetDirectoryName(Path.GetFullPath(libraryPath))
            ?? throw new InvalidOperationException("Cannot determine the package directory.");

        string? videoPath = Environment.GetEnvironmentVariable("UFEEL_VIDEO_PATH");
        return new HarnessPaths(
            UFeelPackageLayout.FromRoot(packageDirectory),
            string.IsNullOrWhiteSpace(videoPath) ? null : Path.GetFullPath(videoPath));
    }
}
