#nullable enable

using System;

namespace UFeel
{
    public enum CameraFormat
    {
        Any = 0,

        /// <summary>Compressed: 720p and more at full frame rate on USB 2.</summary>
        Mjpg = 1,
        Yuyv = 2,
    }

    public sealed class CameraDevice
    {
        public CameraDevice(string id, string name, bool isInfrared, bool isDefault = false)
        {
            Id = id ?? throw new ArgumentNullException(nameof(id));
            Name = name ?? throw new ArgumentNullException(nameof(name));
            IsInfrared = isInfrared;
            IsDefault = isDefault;
        }

        /// <summary>Gets the identifier used to select the camera, stable while it stays plugged in the same port.</summary>
        public string Id { get; }

        public string Name { get; }

        /// <summary>Gets a value indicating whether the camera only gives grey images, like the infrared camera of many laptops.</summary>
        public bool IsInfrared { get; }

        /// <summary>Gets a value indicating whether this is the camera of the frame source, used when none is selected.</summary>
        public bool IsDefault { get; }
    }
}
