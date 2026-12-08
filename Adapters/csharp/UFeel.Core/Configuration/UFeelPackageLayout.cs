#nullable enable

using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel
{
    public enum SpeechLanguage
    {
        French,
        English,
        German,
    }

    public sealed class UFeelPackageLayout
    {
        private UFeelPackageLayout(string rootDirectory, string modelDirectory, string? speechModelPath)
        {
            RootDirectory = rootDirectory;
            ModelDirectory = modelDirectory;
            SpeechModelPath = speechModelPath;
        }

        public string RootDirectory { get; }

        /// <summary>Gets the models/ directory, or the root itself when the package has none (e.g. heart-rate only).</summary>
        public string ModelDirectory { get; }

        /// <summary>Gets the speech model path, or null when the package has no model for the language.</summary>
        public string? SpeechModelPath { get; }

        /// <summary>
        /// Loads the native library of the package when it holds one, so create the layout before any other UFeel call.
        /// </summary>
        public static UFeelPackageLayout FromRoot(string rootDirectory, SpeechLanguage language = SpeechLanguage.French)
        {
            if (string.IsNullOrWhiteSpace(rootDirectory))
                throw new ArgumentException("A package directory is required.", nameof(rootDirectory));

            string root = Path.GetFullPath(rootDirectory);
            if (!Directory.Exists(root))
                throw new DirectoryNotFoundException($"UFeel package directory not found: {root}");

            string models = Path.Combine(root, "models");
            if (!Directory.Exists(models))
                models = root;

            WrapperLibrary.LoadFrom(root);
            return new UFeelPackageLayout(root, models, FindSpeechModel(models, language));
        }

        /// <summary>
        /// Uses the package of this platform (linux/, windows/ or macos/) in a folder holding one package per platform:
        /// an adapter folder, a release folder or package/release.
        /// </summary>
        public static UFeelPackageLayout FromRelease(string releaseDirectory, SpeechLanguage language = SpeechLanguage.French)
        {
            if (string.IsNullOrWhiteSpace(releaseDirectory))
                throw new ArgumentException("A release directory is required.", nameof(releaseDirectory));

            return FromRoot(Path.Combine(releaseDirectory, PlatformDirectoryName()), language);
        }

        public string? SpeechModelPathFor(SpeechLanguage language)
        {
            return FindSpeechModel(ModelDirectory, language);
        }

        private static string PlatformDirectoryName()
        {
            if (RuntimeInformation.IsOSPlatform(OSPlatform.Windows))
                return "windows";

            return RuntimeInformation.IsOSPlatform(OSPlatform.OSX) ? "macos" : "linux";
        }

        private static string? FindSpeechModel(string modelDirectory, SpeechLanguage language)
        {
            string speechDirectory = Path.Combine(modelDirectory, "SpeechToText");
            if (!Directory.Exists(speechDirectory))
                return null;

            // e.g. vosk-model-small-fr-0.22, vosk-model-small-en-us-0.15
            return Directory
                .GetDirectories(speechDirectory, $"vosk-model-*-{LanguageCode(language)}-*")
                .OrderBy(path => path, StringComparer.Ordinal)
                .LastOrDefault();
        }

        private static string LanguageCode(SpeechLanguage language)
        {
            return language switch
            {
                SpeechLanguage.French => "fr",
                SpeechLanguage.English => "en",
                SpeechLanguage.German => "de",
                _ => throw new ArgumentOutOfRangeException(nameof(language), language, null),
            };
        }
    }
}
