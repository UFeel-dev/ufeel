#nullable enable

using System;
using System.Globalization;
using System.IO;

namespace UFeel
{
    /// <summary>The remembered faces, and one folder per person for their name and calibrations.</summary>
    public sealed class PeopleStore
    {
        public const string FileName = "people-v1.txt";

        private const string ProfilesFolder = "People";
        private const string NameFile = "name.txt";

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

            return ProfileStorage.CreateDirectoryFor(Path) && processor.SavePeople(Path);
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

        /// <summary>Gets the name given to this person, null without one.</summary>
        public string? Name(uint personId)
        {
            try
            {
                string path = NamePath(personId);
                string name = File.Exists(path) ? File.ReadAllText(path).Trim() : string.Empty;
                return name.Length > 0 ? name : null;
            }
            catch (Exception exception) when (exception is IOException or UnauthorizedAccessException)
            {
                return null;
            }
        }

        /// <summary>An empty name removes it. False when the file could not be changed.</summary>
        public bool SetName(uint personId, string name)
        {
            if (name is null)
                throw new ArgumentNullException(nameof(name));

            string path = NamePath(personId);
            try
            {
                if (string.IsNullOrWhiteSpace(name))
                {
                    if (File.Exists(path))
                        File.Delete(path);
                }
                else
                {
                    if (!ProfileStorage.CreateDirectoryFor(path))
                        return false;

                    File.WriteAllText(path, name.Trim());
                }

                return true;
            }
            catch (Exception exception) when (exception is IOException or UnauthorizedAccessException)
            {
                return false;
            }
        }

        /// <summary>Removes the name and calibrations of this person, not their face.</summary>
        public bool RemoveProfiles(uint personId) => ProfileStorage.RemoveFolder(FolderOf(personId));

        /// <summary>Removes every face, name and calibration.</summary>
        public bool Remove()
        {
            bool removed = ProfileStorage.RemoveFiles(Path);
            return ProfileStorage.RemoveFolder(RootFolder) && removed;
        }

        private string RootFolder => System.IO.Path.Combine(System.IO.Path.GetDirectoryName(Path) ?? string.Empty, ProfilesFolder);

        private string NamePath(uint personId) => System.IO.Path.Combine(FolderOf(personId), NameFile);

        private string FolderOf(uint personId)
        {
            if (personId == 0)
                throw new ArgumentOutOfRangeException(nameof(personId));

            return System.IO.Path.Combine(RootFolder, personId.ToString(CultureInfo.InvariantCulture));
        }
    }
}
