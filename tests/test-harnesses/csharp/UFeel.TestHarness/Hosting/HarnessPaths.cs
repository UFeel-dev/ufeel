using UFeel;

namespace UFeelTest;

/// <summary>
/// Package locations, from UFEEL_PACKAGE_PATH (path to libufeel_wrapper.so, set by build.sh), and the
/// optional video file played instead of the camera, from UFEEL_VIDEO_PATH.
/// </summary>
internal sealed record HarnessPaths(string LibraryPath, UFeelPackageLayout Layout, string? VideoPath)
{
    public static HarnessPaths FromEnvironment()
    {
        string? libraryPath = Environment.GetEnvironmentVariable("UFEEL_PACKAGE_PATH");
        if (string.IsNullOrWhiteSpace(libraryPath))
            throw new InvalidOperationException("UFEEL_PACKAGE_PATH is not set.");

        libraryPath = Path.GetFullPath(libraryPath);
        string packageDirectory = Path.GetDirectoryName(libraryPath)
            ?? throw new InvalidOperationException("Cannot determine the package directory.");

        string? videoPath = Environment.GetEnvironmentVariable("UFEEL_VIDEO_PATH");
        return new HarnessPaths(
            libraryPath,
            UFeelPackageLayout.FromRoot(packageDirectory),
            string.IsNullOrWhiteSpace(videoPath) ? null : Path.GetFullPath(videoPath));
    }
}
