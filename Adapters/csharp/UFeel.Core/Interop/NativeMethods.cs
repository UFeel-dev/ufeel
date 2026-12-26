#nullable enable

using System;
using System.Runtime.InteropServices;

[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.SafeDirectories)]

namespace UFeel.Interop
{
    // ! must match the exports of ufeel.h, in header order

    internal static class NativeMethods
    {
        internal const string Library = "ufeel_wrapper";

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_get_version();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_set_log_callback(NativeLogCallback? callback, IntPtr userData);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create(
            [MarshalAs(UnmanagedType.LPUTF8Str)] string modelDirectory,
            [MarshalAs(UnmanagedType.LPUTF8Str)] string? speechModelPath,
            in NativeFrameSource frameSource);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_get_create_error();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_supported_features(IntPtr processor, out int features);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_speech_vocabulary(IntPtr processor, IntPtr[]? phrases, int count);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_speech_clear_delay(IntPtr processor, int milliseconds);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_speech_model(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8SpeechModelPath);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_destroy(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update(IntPtr processor, int detectionType);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_from_frame(
            IntPtr processor, int detectionType, in NativeFrame frame);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_from_current_frame(IntPtr processor, int detectionType);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_frame(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_frame(IntPtr processor, in NativeFrame frame);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_get_frame(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_frame(IntPtr frame);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_frame_info(IntPtr processor, out NativeFrame info);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_copy_frame(
            IntPtr processor, [Out] byte[] destination, int destinationSize);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_copy_frame_bgra(
            IntPtr processor, IntPtr destination, int destinationRowBytes, int width, int height);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_cameras_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_select_camera(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string? utf8Id, int width, int height, int format);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_cameras_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_cameras_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_emotions(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_emotions_from_frame(
            IntPtr processor, in NativeFrame frame);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_emotions_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_get_emotions_result_from_frame(
            IntPtr processor, ref NativeFrame frame, NativeEmotionsResultHandler handler);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_emotions_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_emotions_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_begin_emotion_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_emotion_calibration_target(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Emotion);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_finish_emotion_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_cancel_emotion_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_clear_emotion_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_emotion_calibration_progress(
            IntPtr processor, out NativeEmotionCalibrationProgress progress);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_emotion_calibration_diagnostics(
            IntPtr processor, out NativeEmotionCalibrationDiagnostics diagnostics);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_save_emotion_calibration_profile(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_load_emotion_calibration_profile(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_eye_tracking(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_eye_tracking_from_frame(
            IntPtr processor, in NativeFrame frame);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_begin_eye_tracking_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_eye_tracking_calibration_target(
            IntPtr processor, float screenX, float screenY);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_finish_eye_tracking_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_cancel_eye_tracking_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_clear_eye_tracking_calibration(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_eye_tracking_head_weight(IntPtr processor, float weight);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_correct_eye_tracking_drift(IntPtr processor, float screenX, float screenY);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_reset_eye_tracking_drift_correction(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_eye_tracking_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_get_eye_tracking_result_from_frame(
            IntPtr processor, ref NativeFrame frame, NativeEyeTrackingResultHandler handler);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_eye_tracking_calibration_progress(
            IntPtr processor, out NativeEyeTrackingCalibrationProgress progress);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_eye_tracking_calibration_diagnostics(
            IntPtr processor, out NativeEyeTrackingCalibrationDiagnostics diagnostics);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_save_eye_tracking_calibration_profile(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_load_eye_tracking_calibration_profile(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_eye_tracking_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_eye_tracking_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_speech_to_text(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_speech_to_text_enabled(IntPtr processor, int enabled);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_speech_to_text_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_speech_to_text_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_speech_to_text_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_poll_speech_utterance(IntPtr processor, IntPtr utterance);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_speech_utterance();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_speech_utterance(IntPtr utterance);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_speech_endpointer(IntPtr processor, in NativeSpeechEndpointer endpointer);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_is_speech_word_known(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Word, out int known);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_microphones_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_microphone(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string? utf8Id);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_microphones_changed(IntPtr processor, out int changed);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_microphones_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_microphones_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_heart_rate(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_heart_rate_variability(IntPtr processor, out float rmssdMilliseconds);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_heart_rate_pairing_code(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string? utf8Code);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_heart_rate_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_heart_rate_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_heart_rate_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_update_hand_tracking(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_hand_tracking_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_hand_tracking_max_hands(IntPtr processor, int count);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_set_hand_tracking_pointer_area(IntPtr processor, NativeRect area);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_hand_tracking_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_hand_tracking_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_body_tracking_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_body_tracking_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_body_tracking_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_face_recognition_result(IntPtr processor, IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr ufeel_create_face_recognition_result();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void ufeel_free_face_recognition_result(IntPtr result);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_begin_remembering_face(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_cancel_remembering_face(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_get_people(IntPtr processor, [Out] uint[]? ids, int capacity, out int count);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_forget_person(IntPtr processor, uint personId);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_forget_everyone(IntPtr processor);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_save_people(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int ufeel_load_people(
            IntPtr processor, [MarshalAs(UnmanagedType.LPUTF8Str)] string utf8Path);
    }
}
