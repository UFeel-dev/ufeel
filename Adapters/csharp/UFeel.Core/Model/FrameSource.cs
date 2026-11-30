#nullable enable

using System;

namespace UFeel
{
    public enum FrameSourceKind
    {
        Camera = 0,
        VideoFile = 1,
        External = 2,
    }

    /// <summary>Where camera frames come from. External frames come from <see cref="UFeelSession.SubmitFrame"/>.</summary>
    public sealed class FrameSource
    {
        private FrameSource(FrameSourceKind kind, int cameraIndex, string? videoPath, bool loop)
        {
            Kind = kind;
            CameraIndex = cameraIndex;
            VideoPath = videoPath;
            Loop = loop;
        }

        public FrameSourceKind Kind { get; }

        public int CameraIndex { get; }

        public string? VideoPath { get; }

        public bool Loop { get; }

        public static FrameSource Camera(int index = 0)
        {
            if (index < 0)
                throw new ArgumentOutOfRangeException(nameof(index), "The camera index cannot be negative.");

            return new FrameSource(FrameSourceKind.Camera, index, null, false);
        }

        /// <summary>Plays the file at its frame rate.</summary>
        public static FrameSource VideoFile(string path, bool loop = true)
        {
            if (string.IsNullOrWhiteSpace(path))
                throw new ArgumentException("A non-empty path is required.", nameof(path));

            return new FrameSource(FrameSourceKind.VideoFile, 0, path, loop);
        }

        public static FrameSource External() => new(FrameSourceKind.External, 0, null, false);
    }
}
