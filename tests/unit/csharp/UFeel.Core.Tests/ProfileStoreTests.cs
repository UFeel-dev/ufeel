namespace UFeel.Core.Tests;

public sealed class ProfileStoreTests : IDisposable
{
    private readonly string directory = Path.Combine(Path.GetTempPath(), $"ufeel-profiles-{Guid.NewGuid():N}");
    private readonly UFeelProcessor processor = TestEnvironment.ExternalProcessor();

    public ProfileStoreTests()
    {
        Directory.CreateDirectory(directory);
    }

    public void Dispose()
    {
        processor.Dispose();
        Directory.Delete(directory, recursive: true);
    }

    [Fact]
    public void AMissingOrDamagedEyeTrackingProfileIsReported()
    {
        EyeTrackingCalibrationProfileStore store = new(Path.Combine(directory, "eyes.txt"));

        Assert.Equal(ProfileLoadResult.Missing, store.Load(processor));
        File.WriteAllText(store.Path, "damaged");
        Assert.Equal(ProfileLoadResult.Invalid, store.Load(processor));
        Assert.Throws<ArgumentNullException>(() => store.Load(null!));
        Assert.Throws<ArgumentNullException>(() => store.Save(null!));
    }

    [Fact]
    public void AMissingOrDamagedEmotionProfileIsReported()
    {
        EmotionCalibrationProfileStore store = new(Path.Combine(directory, "emotions.txt"));

        Assert.Equal(ProfileLoadResult.Missing, store.Load(processor));
        File.WriteAllText(store.Path, "damaged");
        Assert.Equal(ProfileLoadResult.Invalid, store.Load(processor));
        Assert.Throws<ArgumentNullException>(() => store.Load(null!));
        Assert.Throws<ArgumentNullException>(() => store.Save(null!));
    }

    [Fact]
    public void SavingWithoutACalibrationWritesNothing()
    {
        EyeTrackingCalibrationProfileStore eyeTracking = new(Path.Combine(directory, "new", "eyes.txt"));
        EmotionCalibrationProfileStore emotions = new(Path.Combine(directory, "new", "emotions.txt"));

        AssertNotSaved(() => eyeTracking.Save(processor));
        AssertNotSaved(() => emotions.Save(processor));

        Assert.Empty(Directory.GetFiles(Path.Combine(directory, "new")));
    }

    [Fact]
    public void SavingInAFolderThatCannotExistIsReported()
    {
        string file = Path.Combine(directory, "file");
        File.WriteAllText(file, "a file where the folder belongs");

        Assert.False(new EyeTrackingCalibrationProfileStore(Path.Combine(file, "eyes.txt")).Save(processor));
        Assert.False(new EmotionCalibrationProfileStore(Path.Combine(file, "emotions.txt")).Save(processor));
        Assert.False(new PeopleStore(Path.Combine(file, "people.txt")).Save(processor));
        Assert.False(new PeopleStore(Path.Combine(file, "people.txt")).SetName(1, "Ada"));
    }

    [Fact]
    public void RemovingAProfileAlsoRemovesItsBackup()
    {
        EmotionCalibrationProfileStore store = new(Path.Combine(directory, "emotions.txt"));
        foreach (string suffix in new[] { string.Empty, ".tmp", ".bak" })
            File.WriteAllText(store.Path + suffix, "profile");

        Assert.True(store.Remove());

        Assert.Empty(Directory.GetFiles(directory));
        Assert.True(store.Remove());
    }

    [Fact]
    public void DefaultProfilesAreInTheUserFolder()
    {
        string folder = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "UFeel");

        Assert.Equal(Path.Combine(folder, EyeTrackingCalibrationProfileStore.FileName), EyeTrackingCalibrationProfileStore.CreateDefault().Path);
        Assert.Equal(Path.Combine(folder, EmotionCalibrationProfileStore.FileName), EmotionCalibrationProfileStore.CreateDefault().Path);
        Assert.Equal(Path.Combine(folder, PeopleStore.FileName), PeopleStore.CreateDefault().Path);
        Assert.Throws<ArgumentException>(() => new EmotionCalibrationProfileStore(" "));
    }

    [Fact]
    public void AMissingUserFolderIsCreated()
    {
        if (!OperatingSystem.IsLinux())
            return;

        const string variable = "XDG_DATA_HOME";
        string? previous = Environment.GetEnvironmentVariable(variable);
        string folder = Path.Combine(directory, "missing", "data");
        Environment.SetEnvironmentVariable(variable, folder);
        try
        {
            Assert.Equal(Path.Combine(folder, "UFeel", PeopleStore.FileName), PeopleStore.CreateDefault().Path);
        }
        finally
        {
            Environment.SetEnvironmentVariable(variable, previous);
        }
    }

    [Fact]
    public void ThePeopleStoreRejectsNobodyAndMissingArguments()
    {
        PeopleStore store = new(Path.Combine(directory, PeopleStore.FileName));

        Assert.Throws<ArgumentOutOfRangeException>(() => store.EmotionProfile(0));
        Assert.Throws<ArgumentNullException>(() => store.SetName(1, null!));
        Assert.Throws<ArgumentNullException>(() => store.Load(null!));
        Assert.Throws<ArgumentNullException>(() => store.Save(null!));
        Assert.Equal(ProfileLoadResult.Missing, store.Load(processor));
    }

    [Fact]
    public void ANameThatCannotBeWrittenIsReported()
    {
        PeopleStore store = new(Path.Combine(directory, PeopleStore.FileName));
        File.WriteAllText(Path.Combine(directory, "People"), "a file where the folder belongs");

        Assert.False(store.SetName(1, "Alex"));
        Assert.Null(store.Name(1));
    }

    private static void AssertNotSaved(Func<bool> save)
    {
        try
        {
            Assert.False(save());
        }
        catch (UFeelException exception)
        {
            Assert.Equal(UFeelStatus.InvalidState, exception.Status);
        }
    }
}
