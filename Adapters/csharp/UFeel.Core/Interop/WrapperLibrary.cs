#nullable enable

using System;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;

namespace UFeel.Interop
{
    // netstandard2.1 has no NativeLibrary. A library loaded by its full path is reused by the DllImports of
    // NativeMethods: Windows matches loaded modules by file name, the dynamic linkers by SONAME or install name.
    internal static class WrapperLibrary
    {
        private const int RtldNow = 2;
        private const int LoadWithAlteredSearchPath = 0x8;

        private static readonly string FileName = PlatformFileName();

        /// <summary>Loads the library of the package, if it has one. Its dependencies are found next to it.</summary>
        internal static void LoadFrom(string packageDirectory)
        {
            string path = Path.Combine(packageDirectory, FileName);
            if (!File.Exists(path))
                return;

            if (RuntimeInformation.IsOSPlatform(OSPlatform.Windows))
            {
                if (NativeMethods.LoadLibraryExW(path, IntPtr.Zero, LoadWithAlteredSearchPath) == IntPtr.Zero)
                    throw new DllNotFoundException($"Cannot load {path}: {new Win32Exception(Marshal.GetLastWin32Error()).Message}");
            }
            else if (RuntimeInformation.IsOSPlatform(OSPlatform.OSX))
            {
                if (NativeMethods.MacDlopen(path, RtldNow) == IntPtr.Zero)
                    throw new DllNotFoundException($"Cannot load {path}: {Marshal.PtrToStringUTF8(NativeMethods.MacDlerror())}");
            }
            else if (NativeMethods.LinuxDlopen(path, RtldNow) == IntPtr.Zero)
            {
                throw new DllNotFoundException($"Cannot load {path}: {Marshal.PtrToStringUTF8(NativeMethods.LinuxDlerror())}");
            }
        }

        private static string PlatformFileName()
        {
            if (RuntimeInformation.IsOSPlatform(OSPlatform.Windows))
                return "ufeel_wrapper.dll";

            return RuntimeInformation.IsOSPlatform(OSPlatform.OSX) ? "libufeel_wrapper.dylib" : "libufeel_wrapper.so";
        }

        private static class NativeMethods
        {
            [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)]
            internal static extern IntPtr LoadLibraryExW(string fileName, IntPtr file, int flags);

            [DllImport("libdl.so.2", EntryPoint = "dlopen")]
            internal static extern IntPtr LinuxDlopen([MarshalAs(UnmanagedType.LPUTF8Str)] string fileName, int flags);

            [DllImport("libdl.so.2", EntryPoint = "dlerror")]
            internal static extern IntPtr LinuxDlerror();

            [DllImport("/usr/lib/libSystem.dylib", EntryPoint = "dlopen")]
            internal static extern IntPtr MacDlopen([MarshalAs(UnmanagedType.LPUTF8Str)] string fileName, int flags);

            [DllImport("/usr/lib/libSystem.dylib", EntryPoint = "dlerror")]
            internal static extern IntPtr MacDlerror();
        }
    }
}
