#nullable enable

using System;
using System.Runtime.InteropServices;
using System.Threading;
using UFeel.Interop;

namespace UFeel
{
    public enum UFeelLogLevel
    {
        Debug = 0,
        Info = 1,
        Warning = 2,
        Error = 3,
    }

    public static class UFeelLog
    {
        private static readonly object Sync = new();
        private static readonly NativeLogCallback Callback = Forward;
        private static Action<UFeelLogLevel, string>? handler;

        /// <summary>The handler runs on any thread. Null restores stderr.</summary>
        public static void SetHandler(Action<UFeelLogLevel, string>? value)
        {
            NativeVersion.EnsureCompatible();
            lock (Sync)
            {
                Volatile.Write(ref handler, value);
                NativeMethods.ufeel_set_log_callback(value is null ? null : Callback, IntPtr.Zero);
            }
        }

        [MonoPInvokeCallback(typeof(NativeLogCallback))]
        private static void Forward(int level, IntPtr message, IntPtr userData)
        {
            try
            {
                Volatile.Read(ref handler)?.Invoke((UFeelLogLevel)level, Marshal.PtrToStringUTF8(message) ?? string.Empty);
            }
#pragma warning disable CA1031
            catch (Exception exception)
            {
                Console.Error.WriteLine($"[UFeel] error: The log handler failed: {exception}");
            }
#pragma warning restore CA1031
        }
    }
}
