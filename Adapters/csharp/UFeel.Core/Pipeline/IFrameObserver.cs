#nullable enable

namespace UFeel
{
    public interface IFrameObserver
    {
        /// <summary>Gets a value indicating whether pictures are taken for this observer while no image feature is read.</summary>
        public bool NeedsFrames => true;

        /// <summary>Runs on the session thread after each capture. Must not block (e.g. on the UI thread).</summary>
        public void OnFrameCaptured(UFeelProcessor processor);
    }
}
