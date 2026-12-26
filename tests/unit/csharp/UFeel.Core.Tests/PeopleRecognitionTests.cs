namespace UFeel.Core.Tests;

public sealed class PeopleRecognitionTests : IDisposable
{
    private readonly string directory = Path.Combine(Path.GetTempPath(), $"ufeel-people-{Guid.NewGuid():N}");
    private readonly PeopleStore store;
    private readonly EyeTrackingCalibrationProfileStore eyeTracking;
    private readonly EmotionCalibrationProfileStore emotions;

    public PeopleRecognitionTests()
    {
        store = new PeopleStore(Path.Combine(directory, PeopleStore.FileName));
        eyeTracking = new EyeTrackingCalibrationProfileStore(
            Path.Combine(directory, EyeTrackingCalibrationProfileStore.FileName));
        emotions = new EmotionCalibrationProfileStore(
            Path.Combine(directory, EmotionCalibrationProfileStore.FileName));
    }

    public void Dispose()
    {
        if (Directory.Exists(directory))
            Directory.Delete(directory, recursive: true);
    }

    [Fact]
    public async Task RemembersAPersonAndRecognizesThemInTheNextSession()
    {
        uint person;
        using (UFeelSession session = NewSession(out PeopleRecognition people))
        {
            Assert.True(people.IsSupported);
            Assert.False(people.IsEnabled);
            await Assert.ThrowsAsync<InvalidOperationException>(people.RememberAsync);

            people.SetEnabled(true);
            person = await people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20));

            Assert.NotEqual(0U, person);
            Assert.Equal(person, people.PersonId);
            Assert.Equal(new[] { person }, people.People);
            Assert.False(people.IsRemembering);
            Assert.True(File.Exists(store.Path));

            Assert.Null(people.NameOf(person));
            Assert.False(people.Rename(person + 1, "Nobody"));
            Assert.True(people.Rename(person, " Zoé "));
            Assert.Equal("Zoé", people.NameOf(person));
        }

        using (UFeelSession session = NewSession(out PeopleRecognition people))
        {
            uint changedTo = 0;
            people.PersonChanged += id => changedTo = id;
            Assert.Equal(new[] { person }, people.People);
            Assert.Equal(0U, people.PersonId);
            Assert.Equal("Zoé", people.NameOf(person));

            people.SetEnabled(true);
            Assert.True(TestEnvironment.Eventually(() => session.Latest.FaceRecognition.IsValid));
            Assert.Contains("Person", UFeelText.FaceRecognition(session.Latest.FaceRecognition));
            people.Update(canChangePerson: false);
            Assert.Equal(0U, people.PersonId);
            Assert.True(ChangesTo(people, person));
            Assert.True(TestEnvironment.Eventually(() => changedTo == person));

            people.SetEnabled(false);
            Assert.True(ChangesTo(people, 0));

            Assert.True(people.Rename(person, " "));
            Assert.Null(people.NameOf(person));
            Assert.Null(store.Name(person));
        }
    }

    [Fact]
    public async Task ForgettingRemovesTheFaceAndTheCalibrations()
    {
        using UFeelSession session = NewSession(out PeopleRecognition people);
        people.SetEnabled(true);
        uint first = await people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20));
        string own = people.RecordEmotions().Path;
        Assert.Equal(store.EmotionProfile(first).Path, own);
        Assert.Equal(store.EyeTrackingProfile(first).Path, people.RecordEyeTracking().Path);
        Directory.CreateDirectory(Path.GetDirectoryName(own)!);
        await File.WriteAllTextAsync(own, "damaged");

        Assert.True(people.Rename(first, "Alex"));

        Assert.True(await people.ForgetAsync(first));

        Assert.Empty(people.People);
        Assert.Equal(0U, people.PersonId);
        Assert.Equal(emotions.Path, people.RecordEmotions().Path);
        Assert.Null(people.NameOf(first));
        Assert.Null(store.Name(first));
        Assert.False(File.Exists(own));
        Assert.False(File.Exists(store.Path));

        uint second = await people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20));
        Assert.NotEqual(first, second);
        Assert.True(await people.ForgetEveryoneAsync());
        Assert.Empty(people.People);
        Assert.Equal(0U, people.PersonId);
        Assert.Empty(Directory.GetFileSystemEntries(directory));
    }

    [Fact]
    public async Task ANewPersonTakesNothingFromAnUnreadablePeopleFile()
    {
        const uint firstId = 1;
        Directory.CreateDirectory(directory);
        await File.WriteAllTextAsync(store.Path, "damaged");
        Assert.True(store.SetName(firstId, "Zoé"));
        await File.WriteAllTextAsync(store.EmotionProfile(firstId).Path, "calibration");

        using UFeelSession session = NewSession(out PeopleRecognition people);
        people.SetEnabled(true);

        Assert.Equal(firstId, await people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20)));
        Assert.Null(store.Name(firstId));
        Assert.False(File.Exists(store.EmotionProfile(firstId).Path));
    }

    [Fact]
    public async Task CancellingRemembersNobody()
    {
        using UFeelSession session = NewSession(out PeopleRecognition people);
        people.SetEnabled(true);

        Task<uint> remembering = people.RememberAsync();
        Assert.True(people.IsRemembering);
        await Assert.ThrowsAsync<InvalidOperationException>(people.RememberAsync);
        Assert.True(TestEnvironment.Eventually(
            () => session.Latest.FaceRecognition.Status == FaceRecognitionStatus.Remembering));
        people.CancelRemembering();

        Assert.Equal(0U, await remembering.WaitAsync(TimeSpan.FromSeconds(5)));
        Assert.Empty(people.People);
        Assert.False(File.Exists(store.Path));
    }

    [Fact]
    public async Task ADamagedCalibrationFallsBackToTheSharedOne()
    {
        using UFeelSession session = NewSession(out PeopleRecognition people);
        people.SetEnabled(true);
        uint person = await people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20));
        string own = people.RecordEmotions().Path;
        Directory.CreateDirectory(Path.GetDirectoryName(own)!);
        await File.WriteAllTextAsync(own, "damaged");
        await File.WriteAllTextAsync(emotions.Path, "shared");

        people.SetEnabled(false);
        Assert.True(ChangesTo(people, 0));
        people.SetEnabled(true);
        Assert.True(ChangesTo(people, person));
        Assert.Equal(ProfileLoadResult.Invalid, people.EmotionProfile);

        Assert.True(await people.ResetEmotionsAsync());
        Assert.False(File.Exists(own));
        Assert.True(File.Exists(emotions.Path));
        Assert.True(await people.ResetEmotionsAsync());
        Assert.False(File.Exists(emotions.Path));
    }

    private static bool ChangesTo(PeopleRecognition people, uint person)
    {
        return TestEnvironment.Eventually(() =>
        {
            people.Update(canChangePerson: true);
            return people.PersonId == person;
        });
    }

    private UFeelSession NewSession(out PeopleRecognition people)
    {
        UFeelProcessor processor = TestEnvironment.MovingFaceVideoProcessor();
        UFeelSession session = new(processor);
        people = new PeopleRecognition(session, store, eyeTracking, emotions);
        people.Load(processor);
        session.Start();
        return session;
    }

    [Fact]
    public async Task AFaceWhoseOldFilesCannotBeRemovedIsNotSaved()
    {
        if (OperatingSystem.IsWindows() || Environment.UserName == "root")
            return;

        DirectoryInfo old = Directory.CreateDirectory(Path.Combine(directory, "People", "1"));
        await File.WriteAllTextAsync(Path.Combine(old.FullName, "name.txt"), "Old owner");
        File.SetUnixFileMode(old.FullName, UnixFileMode.UserRead | UnixFileMode.UserExecute);
        try
        {
            using UFeelSession session = NewSession(out PeopleRecognition people);
            people.SetEnabled(true);

            await Assert.ThrowsAsync<IOException>(() => people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20)));

            Assert.False(File.Exists(store.Path));
        }
        finally
        {
            File.SetUnixFileMode(old.FullName, UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute);
        }
    }

    [Fact]
    public async Task AFaceThatCannotBeSavedIsForgotten()
    {
        await File.WriteAllTextAsync(directory, "a file where the folder belongs");
        try
        {
            using UFeelSession session = NewSession(out PeopleRecognition people);
            people.SetEnabled(true);

            await Assert.ThrowsAsync<IOException>(() => people.RememberAsync().WaitAsync(TimeSpan.FromSeconds(20)));

            Assert.Empty(people.People);
            Assert.Empty(await session.ExecuteAsync(processor => processor.GetPeople()));
        }
        finally
        {
            File.Delete(directory);
        }
    }
}
