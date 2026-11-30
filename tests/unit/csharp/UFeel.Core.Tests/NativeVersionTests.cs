namespace UFeel.Core.Tests;

public class NativeVersionTests
{
    [Fact]
    public void AdapterRequiresTheVersionOfThisRepository()
    {
        Assert.Equal(NativeVersion.Required, TestEnvironment.Version);
    }

    [Fact]
    public void LoadedLibraryHasTheVersionOfThisRepository()
    {
        _ = TestEnvironment.PackageDirectory;

        Assert.Equal(TestEnvironment.Version, NativeVersion.Loaded());
        NativeVersion.EnsureCompatible();
    }

    [Theory]
    [InlineData("2.0.0", "2.0.0", true)]
    [InlineData("2.3.1", "2.1.0", true)]
    [InlineData("2.1.0-rc.1", "2.1.4", true)]
    [InlineData("1.9.0", "2.0.0", false)]
    [InlineData("3.0.0", "2.0.0", false)]
    [InlineData("2.0.9", "2.1.0", false)]
    [InlineData("two", "2.0.0", false)]
    [InlineData(null, "2.0.0", false)]
    public void ComparesMajorAndMinorVersions(string? native, string required, bool compatible)
    {
        Assert.Equal(compatible, NativeVersion.IsCompatible(native, required));
    }
}
