#nullable enable

using System;
using System.Globalization;

namespace UFeel
{
    /// <summary>The remembered faces, and one folder per person for their own calibrations.</summary>
    public sealed class PeopleStore
    {
        public const string FileName = "people-v1.txt";

        private const string ProfilesFolder = "People";

        public PeopleStore(string path)
        {
            Path = ProfileStorage.AbsolutePath(path);
        }

        public string Path { get; }

        public static PeopleStore CreateDefault() => new(ProfileStorage.DefaultPath(FileName));

        /// <summary>Invalid also when the faces were recorded with another recognition model.</summary>
        public ProfileLoadResult Load(UFeelProcessor processor)
        {
            if (processor is null)
                throw new ArgumentNullException(nameof(processor));

            if (!ProfileStorage.HasFiles(Path))
                return ProfileLoadResult.Missing;

            return processor.LoadPeople(Path) ? ProfileLoadResult.Loaded : ProfileLoadResult.Invalid;
        }

        public bool Save(UFeelProcessor processor)
        {
            if (processor is null)
                throw new ArgumentNullException(nameof(processor));

            ProfileStorage.CreateDirectoryFor(Path);
            return processor.SavePeople(Path);
        }

        public EyeTrackingCalibrationProfileStore EyeTrackingProfile(uint personId)
        {
            return new EyeTrackingCalibrationProfileStore(
                System.IO.Path.Combine(FolderOf(personId), EyeTrackingCalibrationProfileStore.FileName));
        }

        public EmotionCalibrationProfileStore EmotionProfile(uint personId)
        {
            return new EmotionCalibrationProfileStore(
                System.IO.Path.Combine(FolderOf(personId), EmotionCalibrationProfileStore.FileName));
        }

        /// <summary>Removes the calibrations of this person, not their face.</summary>
        public bool RemoveProfiles(uint personId) => ProfileStorage.RemoveFolder(FolderOf(personId));

        /// <summary>Removes every face and every person's calibrations.</summary>
        public bool Remove()
        {
            bool removed = ProfileStorage.RemoveFiles(Path);
            return ProfileStorage.RemoveFolder(RootFolder) && removed;
        }

        private string RootFolder => System.IO.Path.Combine(System.IO.Path.GetDirectoryName(Path)!, ProfilesFolder);

        private string FolderOf(uint personId)
        {
            if (personId == 0)
                throw new ArgumentOutOfRangeException(nameof(personId));

            return System.IO.Path.Combine(RootFolder, personId.ToString(CultureInfo.InvariantCulture));
        }
    }
}
