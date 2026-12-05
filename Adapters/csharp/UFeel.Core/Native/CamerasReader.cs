#nullable enable

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using UFeel.Interop;

namespace UFeel.Native
{
    internal sealed class CamerasReader : IDisposable
    {
        private static readonly int ItemSize = Marshal.SizeOf<NativeCamera>();

        private readonly NativeResultBuffer buffer = new(
            NativeMethods.ufeel_create_cameras_result,
            NativeMethods.ufeel_free_cameras_result,
            "cameras");

        public IReadOnlyList<CameraDevice> Read(IntPtr processor)
        {
            UFeelException.ThrowIfFailed(
                (UFeelStatus)NativeMethods.ufeel_get_cameras_result(processor, buffer.Pointer),
                "list the cameras");

            NativeCamerasResult result = Marshal.PtrToStructure<NativeCamerasResult>(buffer.Pointer);
            if (result.Count < 0 || (result.Count > 0 && result.Cameras == IntPtr.Zero))
                throw new InvalidOperationException("The native cameras result has an invalid buffer.");

            CameraDevice[] cameras = new CameraDevice[result.Count];
            for (int i = 0; i < result.Count; i++)
            {
                NativeCamera item = Marshal.PtrToStructure<NativeCamera>(IntPtr.Add(result.Cameras, checked(i * ItemSize)));
                string? id = Marshal.PtrToStringUTF8(item.Id);
                string? name = Marshal.PtrToStringUTF8(item.Name);
                if (id is null || name is null)
                    throw new InvalidOperationException("The native cameras result has a null id or name.");

                cameras[i] = new CameraDevice(id, name, item.IsInfrared != 0, item.IsDefault != 0);
            }

            return cameras;
        }

        public void Dispose() => buffer.Dispose();
    }
}
