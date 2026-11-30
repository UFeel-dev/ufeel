#nullable enable

using System;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel
{
    public static class NativeVersion
    {
        /// <summary>The native library version this adapter was written for.</summary>
        public const string Required = "2.0.0";

        /// <summary>Null when the library predates ufeel_get_version.</summary>
        public static string? Loaded()
        {
            try
            {
                return Marshal.PtrToStringAnsi(NativeMethods.ufeel_get_version());
            }
            catch (EntryPointNotFoundException)
            {
                return null;
            }
        }

        /// <summary>Same major version, and a minor version at least the required one.</summary>
        public static bool IsCompatible(string? native, string required = Required)
        {
            return TryParse(native, out int major, out int minor) &&
                TryParse(required, out int requiredMajor, out int requiredMinor) &&
                major == requiredMajor &&
                minor >= requiredMinor;
        }

        public static void EnsureCompatible()
        {
            string? loaded = Loaded();
            if (IsCompatible(loaded))
                return;

            throw new InvalidOperationException(
                $"The UFeel native library is version {loaded ?? "older than 2.0.0"}, " +
                $"this adapter needs {Required} or a later minor version. Update the library and the adapter together.");
        }

        private static bool TryParse(string? version, out int major, out int minor)
        {
            major = 0;
            minor = 0;
            if (version is null)
                return false;

            string[] parts = version.Split('-')[0].Split('.');
            return parts.Length == 3 &&
                int.TryParse(parts[0], out major) &&
                int.TryParse(parts[1], out minor) &&
                int.TryParse(parts[2], out _);
        }
    }
}
