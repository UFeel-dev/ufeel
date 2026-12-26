// NOLINTBEGIN

#ifndef UFEEL_H
#define UFEEL_H

#include <stdint.h>

#if defined(_WIN32)
#if defined(UFEEL_BUILDING_LIBRARY)
#define UFEEL_API __declspec(dllexport)
#else
#define UFEEL_API __declspec(dllimport)
#endif
#else
#define UFEEL_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UFeelProcessor UFeelProcessor;

/** An image frame or frame-info record. For input frames, dataSize is the readable buffer size.
 * Release frames returned by ufeel_get_frame() with ufeel_free_frame(). */
typedef struct
{
    uint8_t* data;
    int32_t width;
    int32_t height;
    int32_t channels;
    int32_t stride;
    uint64_t dataSize;
} UFeelFrame;

typedef enum
{
    UFEEL_LOG_LEVEL_DEBUG = 0,
    UFEEL_LOG_LEVEL_INFO = 1,
    UFEEL_LOG_LEVEL_WARNING = 2,
    UFEEL_LOG_LEVEL_ERROR = 3
} UFeelLogLevel;

/** level is a UFeelLogLevel value. utf8Message is valid only during the call. */
typedef void (*UFeelLogCallback)(int32_t level, const char* utf8Message, void* userData);

/** Status returned by functions that can fail. */
typedef enum
{
    UFEEL_STATUS_OK = 0,
    UFEEL_STATUS_NO_EMOTIONS = 1,
    UFEEL_STATUS_NO_EYE_TRACKING = 2,
    UFEEL_STATUS_NO_SPEECH = 3,
    UFEEL_STATUS_NO_HEARTRATE = 4,
    UFEEL_STATUS_INVALID_ARGUMENT = 5,
    UFEEL_STATUS_INVALID_STATE = 6,
    UFEEL_STATUS_EYE_TRACKING_CALIBRATION_FAILED = 7,
    UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED = 8,
    UFEEL_STATUS_INTERNAL_ERROR = 9,
    UFEEL_STATUS_INVALID_PROCESSOR = 10,
    UFEEL_STATUS_INVALID_FRAME = 11,
    UFEEL_STATUS_UNSUPPORTED_FEATURE = 12,
    UFEEL_STATUS_EMOTION_CALIBRATION_FAILED = 13,
    UFEEL_STATUS_EMOTION_PROFILE_FAILED = 14,
    UFEEL_STATUS_CAMERA_UNAVAILABLE = 15,
    UFEEL_STATUS_NO_HAND_TRACKING = 16,
    UFEEL_STATUS_NO_BODY_TRACKING = 17,
    UFEEL_STATUS_NO_FACE_RECOGNITION = 18,
    UFEEL_STATUS_PEOPLE_FILE_FAILED = 19,
} UFeelStatus;

/** Feature flags for the detectionType parameters and ufeel_get_supported_features(). */
typedef enum
{
    UFEEL_DETECTION_EMOTIONS = 1 << 0,
    UFEEL_DETECTION_EYE_TRACKING = 1 << 1,
    UFEEL_DETECTION_SPEECH_TO_TEXT = 1 << 2,
    UFEEL_DETECTION_HEART_RATE = 1 << 3,
    UFEEL_DETECTION_HAND_TRACKING = 1 << 4,
    UFEEL_DETECTION_BODY_TRACKING = 1 << 5,
    UFEEL_DETECTION_FACE_RECOGNITION = 1 << 6
} UFeelDetectionType;

typedef enum
{
    UFEEL_FRAME_SOURCE_CAMERA = 0,
    UFEEL_FRAME_SOURCE_VIDEO_FILE = 1,
    UFEEL_FRAME_SOURCE_EXTERNAL = 2
} UFeelFrameSourceKind;

/** Where image frames come from. CAMERA opens cameraIndex. VIDEO_FILE plays utf8VideoPath, an MJPEG
 * .avi video or an image sequence (frame_000.png or frame_%03d.png), at its frame rate, again from
 * the start when loop is non-zero. EXTERNAL opens no device: frames come
 * from ufeel_set_frame() or the *_from_frame functions, and ufeel_update_frame() returns
 * UFEEL_STATUS_INVALID_FRAME. */
typedef struct
{
    int32_t kind;
    int32_t cameraIndex;
    const char* utf8VideoPath;
    int32_t loop;
} UFeelFrameSource;

typedef enum
{
    UFEEL_CAMERA_FORMAT_ANY = 0,
    UFEEL_CAMERA_FORMAT_MJPG = 1,
    UFEEL_CAMERA_FORMAT_YUYV = 2
} UFeelCameraFormat;

/** A video capture device. id stays the same across runs while the camera stays plugged in the same
 * port, name is for display. isInfrared marks a camera with grey formats only, like the infrared
 * camera of many laptops. isDefault marks the camera of the frame source, used when none is
 * selected. */
typedef struct
{
    char* id;
    char* name;
    int32_t isInfrared;
    int32_t isDefault;
} UFeelCamera;

typedef struct
{
    int32_t count;
    UFeelCamera* cameras;
} UFeelCamerasResult;

/** A region of the frame, normalized to 0..1 with the origin at the top-left corner. */
typedef struct
{
    float x;
    float y;
    float width;
    float height;
} UFeelRect;

//? EMOTIONS

/** One named emotion and its score, owned by the result that holds it. */
typedef struct
{
    char* name;
    float value;
} UFeelPair;

/** Status describing whether an emotion result is usable. FACE_UNAVAILABLE means no face was
 * detected in the frame. NO_EMOTION means a face is visible but no emotion passed its threshold.
 * VALID means a face is visible and at least one emotion is active. CALIBRATING means a face is
 * visible while an emotion calibration records it, so no emotion is reported. The feature status
 * enums give a shared name the same value. */
typedef enum
{
    UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR = 0,
    UFEEL_EMOTIONS_STATUS_INVALID_PROCESSOR = 1,
    UFEEL_EMOTIONS_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE = 4,
    UFEEL_EMOTIONS_STATUS_FACE_UNAVAILABLE = 5,
    UFEEL_EMOTIONS_STATUS_CALIBRATING = 6,
    UFEEL_EMOTIONS_STATUS_VALID = 7,
    UFEEL_EMOTIONS_STATUS_NO_EMOTION = 8
} UFeelEmotionsStatus;

/** Where the valence and arousal come from. EMOTIONS derives them from `scores`, so they add no
 * information to them. MODEL reads them from the face, with a model that outputs them. */
typedef enum
{
    UFEEL_AFFECT_SOURCE_NONE = 0,
    UFEEL_AFFECT_SOURCE_EMOTIONS = 1,
    UFEEL_AFFECT_SOURCE_MODEL = 2
} UFeelAffectSource;

/** How pleasant (valence) and how activated (arousal) the face looks, smoothed, from -1 to 1 with 0
 * as the neutral midpoint. Only valid when `source`, a UFeelAffectSource value, is not NONE. */
typedef struct
{
    int32_t source;
    float valence;
    float arousal;
} UFeelAffect;

/** `status` is a UFeelEmotionsStatus value. `emotions` holds the smoothed emotions that passed
 * their threshold. `scores` holds every class's probability for the processed frame, after the
 * personal calibration when one is active. `face` is set when `hasFace` is non-zero. */
typedef struct
{
    int32_t status;
    int32_t count;
    UFeelPair* emotions;
    int32_t scoreCount;
    UFeelPair* scores;
    int32_t hasFace;
    UFeelRect face;
    UFeelAffect affect;
} UFeelEmotionsResult;

/** One target per acted emotion. */
typedef struct
{
    int32_t targetsWithEnoughSamples;
    int32_t targetCount;
    int32_t samplesForCurrentTarget;
    int32_t requiredSamplesPerTarget;
} UFeelEmotionCalibrationProgress;

/** Diagnostic measurements from the most recent emotion calibration. failureReason: 0 none, 1 not
 * calibrating, 2 model without features, 3 missing emotions, 4 insufficient samples, 5 fit failed,
 * 6 indistinct expressions. Accuracies are 0..1, measured on held-out halves of each recording.
 * weakestTarget indexes the targets in the order they were first set, or is -1. */
typedef struct
{
    int32_t failureReason;
    int32_t targetCount;
    int32_t targetsWithEnoughSamples;
    int32_t minimumSamples;
    int32_t maximumSamples;
    float meanAccuracy;
    int32_t weakestTarget;
    float weakestTargetAccuracy;
} UFeelEmotionCalibrationDiagnostics;

//? GAZE

/** Status describing whether an eye-tracking estimate is currently usable. */
typedef enum
{
    UFEEL_EYE_TRACKING_STATUS_INTERNAL_ERROR = 0,
    UFEEL_EYE_TRACKING_STATUS_INVALID_PROCESSOR = 1,
    UFEEL_EYE_TRACKING_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_EYE_TRACKING_STATUS_DISABLED = 3,
    UFEEL_EYE_TRACKING_STATUS_FRAME_UNAVAILABLE = 4,
    UFEEL_EYE_TRACKING_STATUS_FACE_UNAVAILABLE = 5,
    UFEEL_EYE_TRACKING_STATUS_CALIBRATING = 6,
    UFEEL_EYE_TRACKING_STATUS_VALID = 7,
    UFEEL_EYE_TRACKING_STATUS_NOT_CALIBRATED = 8,
    UFEEL_EYE_TRACKING_STATUS_LOW_QUALITY = 9
} UFeelEyeTrackingStatus;

/** Bit flags indicating the estimated eye_tracking direction. Multiple flags may be set. */
typedef enum
{
    UFEEL_EYE_TRACKING_DIRECTION_NONE = 0,
    UFEEL_EYE_TRACKING_DIRECTION_LEFT = 1 << 0,
    UFEEL_EYE_TRACKING_DIRECTION_RIGHT = 1 << 1,
    UFEEL_EYE_TRACKING_DIRECTION_UP = 1 << 2,
    UFEEL_EYE_TRACKING_DIRECTION_DOWN = 1 << 3,
    UFEEL_EYE_TRACKING_DIRECTION_CENTER = 1 << 4
} UFeelEyeTrackingDirection;

typedef enum
{
    UFEEL_EYE_STATE_NONE = 0,
    UFEEL_EYE_STATE_TRACKED = 1 << 0,
    UFEEL_EYE_STATE_LEFT_CLOSED = 1 << 1,
    UFEEL_EYE_STATE_RIGHT_CLOSED = 1 << 2
} UFeelEyeState;

/** Estimated eye-tracking coordinates and diagnostics for the current video frame. `status` is a
 * UFeelEyeTrackingStatus value for `x`/`y` (0..1). `gazeX`/`gazeY` are -1..1 (1 = right/bottom
 * screen edge), openness is 0..1. */
typedef struct
{
    int32_t status;
    float x;
    float y;
    float recordedX;
    float recordedY;
    float confidence;
    int32_t directions;
    float gazeX;
    float gazeY;
    float leftOpenness;
    float rightOpenness;
    int32_t eyeState;
    uint32_t blinkCount;
    float eyesClosedSeconds;
} UFeelEyeTrackingResult;

/** Progress of the active eye tracking calibration session. */
typedef struct
{
    int32_t targetsWithEnoughSamples;
    int32_t targetCount;
    int32_t samplesForCurrentTarget;
    int32_t requiredSamplesPerTarget;
} UFeelEyeTrackingCalibrationProgress;

/** Diagnostic measurements from the most recent eye tracking calibration. */
typedef struct
{
    int32_t failureReason;
    int32_t inputTargetCount;
    int32_t targetsWithEnoughRawSamples;
    int32_t targetsWithEnoughRetainedSamples;
    int32_t validTargetCount;
    int32_t minimumRetainedSamples;
    int32_t maximumRetainedSamples;
    float horizontalSpan;
    float verticalSpan;
    float meanCrossValidationError;
    float maximumCrossValidationError;
    int32_t crossValidationTargetsEvaluated;
    int32_t meanErrorExceeded;
    int32_t maximumErrorExceeded;
    int32_t regressionFailures;
    int32_t invalidTargetCount;
    int32_t targetsWithInsufficientRawSamples;
    int32_t targetsWithInsufficientRetainedSamples;
} UFeelEyeTrackingCalibrationDiagnostics;

//? SPEECH

typedef enum
{
    UFEEL_SPEECH_STATUS_INTERNAL_ERROR = 0,
    UFEEL_SPEECH_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_SPEECH_STATUS_DISABLED = 3,
    UFEEL_SPEECH_STATUS_VALID = 7,
    UFEEL_SPEECH_STATUS_NO_SPEECH = 8
} UFeelSpeechStatus;

/** Latest speech transcription and its UFeelSpeechStatus value. The text is cleared after the
 * delay set with ufeel_set_speech_clear_delay() (3 seconds by default). */
typedef struct
{
    int32_t status;
    char* speech;
} UFeelSpeechToTextResult;

/** A microphone usable for speech-to-text. id is stable across runs, name is for display.
 * isDefault marks the system default one, used when none is selected. */
typedef struct
{
    char* id;
    char* name;
    int32_t isDefault;
} UFeelMicrophone;

typedef struct
{
    int32_t count;
    UFeelMicrophone* microphones;
} UFeelMicrophonesResult;

/** One recognized word. word is "[unk]" for speech outside the vocabulary. confidence is from 0
 * to 1, start and end are seconds since the utterance began. */
typedef struct
{
    char* word;
    float confidence;
    float start;
    float end;
} UFeelSpeechWord;

/** A hypothesis of one utterance. Partial events (isFinal 0) of the same utteranceId come while
 * the player speaks, each with a different text, then one final event. peakLevel and meanLevel
 * are microphone RMS levels from 0 to 1 over the utterance. timestampMilliseconds is a steady
 * clock value. */
typedef struct
{
    int64_t utteranceId;
    int32_t isFinal;
    int32_t wordCount;
    char* text;
    UFeelSpeechWord* words;
    float peakLevel;
    float meanLevel;
    int64_t timestampMilliseconds;
} UFeelSpeechUtterance;

typedef enum
{
    UFEEL_SPEECH_ENDPOINTER_DEFAULT = 0,
    UFEEL_SPEECH_ENDPOINTER_SHORT = 1,
    UFEEL_SPEECH_ENDPOINTER_LONG = 2,
    UFEEL_SPEECH_ENDPOINTER_VERY_LONG = 3
} UFeelSpeechEndpointerMode;

/** How the recognizer decides an utterance ended. endSilenceSeconds is the silence after the last
 * word that closes an utterance, 0.5 by default. It is never shorter than the end the speech model
 * detects by itself, 0.2 s with the bundled models or up to 0.7 s when they are unsure of the last
 * words. maxSeconds is the longest utterance. mode and startMaxSeconds are accepted but have no
 * effect. All delays must be positive. */
typedef struct
{
    int32_t mode;
    float startMaxSeconds;
    float endSilenceSeconds;
    float maxSeconds;
} UFeelSpeechEndpointer;

//? HEARTRATE

typedef enum
{
    UFEEL_HEARTRATE_STATUS_INTERNAL_ERROR = 0,
    UFEEL_HEARTRATE_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_HEARTRATE_STATUS_VALID = 7,
    UFEEL_HEARTRATE_STATUS_NO_DATA = 8,
    UFEEL_HEARTRATE_STATUS_REQUEST_FAILED = 9,
    UFEEL_HEARTRATE_STATUS_JSON_PARSE_ERROR = 10,
    UFEEL_HEARTRATE_STATUS_JSON_PARSE_OUT_OF_RANGE = 11,
    UFEEL_HEARTRATE_STATUS_WRONG_PAIRING_CODE = 12
} UFeelHeartRateStatus;

typedef struct
{
    int32_t status;
    uint32_t bpm;
} UFeelHeartRateResult;

//? HANDS

#define UFEEL_HAND_LANDMARK_COUNT 21
#define UFEEL_HAND_FINGER_COUNT 5
#define UFEEL_HAND_MAX_COUNT 2

/** HAND_UNAVAILABLE means the frame was processed and holds no hand. */
typedef enum
{
    UFEEL_HAND_TRACKING_STATUS_INTERNAL_ERROR = 0,
    UFEEL_HAND_TRACKING_STATUS_INVALID_PROCESSOR = 1,
    UFEEL_HAND_TRACKING_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_HAND_TRACKING_STATUS_FRAME_UNAVAILABLE = 4,
    UFEEL_HAND_TRACKING_STATUS_HAND_UNAVAILABLE = 5,
    UFEEL_HAND_TRACKING_STATUS_VALID = 7
} UFeelHandTrackingStatus;

/** The player's own left or right hand. */
typedef enum
{
    UFEEL_HANDEDNESS_LEFT = 0,
    UFEEL_HANDEDNESS_RIGHT = 1
} UFeelHandedness;

/** Gestures of the MediaPipe gesture recognizer. A gesture replaces the previous one once it was
 * seen for 0.1 s. */
typedef enum
{
    UFEEL_HAND_GESTURE_NONE = 0,
    UFEEL_HAND_GESTURE_FIST = 1,
    UFEEL_HAND_GESTURE_OPEN_PALM = 2,
    UFEEL_HAND_GESTURE_POINTING_UP = 3,
    UFEEL_HAND_GESTURE_THUMB_DOWN = 4,
    UFEEL_HAND_GESTURE_THUMB_UP = 5,
    UFEEL_HAND_GESTURE_VICTORY = 6,
    UFEEL_HAND_GESTURE_I_LOVE_YOU = 7
} UFeelHandGesture;

/** Direction of a quick hand move, as the player sees it: LEFT is toward the player's left. */
typedef enum
{
    UFEEL_HAND_SWIPE_NONE = 0,
    UFEEL_HAND_SWIPE_LEFT = 1,
    UFEEL_HAND_SWIPE_RIGHT = 2,
    UFEEL_HAND_SWIPE_UP = 3,
    UFEEL_HAND_SWIPE_DOWN = 4
} UFeelHandSwipe;

/** Bit flags for extendedFingers. fingerCurl uses the same order, thumb first. */
typedef enum
{
    UFEEL_FINGER_THUMB = 1 << 0,
    UFEEL_FINGER_INDEX = 1 << 1,
    UFEEL_FINGER_MIDDLE = 1 << 2,
    UFEEL_FINGER_RING = 1 << 3,
    UFEEL_FINGER_PINKY = 1 << 4
} UFeelFinger;

/** Bit flags telling how the player should move the hand to keep it tracked. The edges are those
 * of the mirrored camera view: LEFT_EDGE is the player's left. */
typedef enum
{
    UFEEL_HAND_FEEDBACK_NONE = 0,
    UFEEL_HAND_FEEDBACK_TOO_CLOSE = 1 << 0,
    UFEEL_HAND_FEEDBACK_TOO_FAR = 1 << 1,
    UFEEL_HAND_FEEDBACK_LEFT_EDGE = 1 << 2,
    UFEEL_HAND_FEEDBACK_RIGHT_EDGE = 1 << 3,
    UFEEL_HAND_FEEDBACK_TOP_EDGE = 1 << 4,
    UFEEL_HAND_FEEDBACK_BOTTOM_EDGE = 1 << 5
} UFeelHandFeedback;

typedef struct
{
    float x;
    float y;
    float z;
} UFeelPoint3;

/** One tracked hand. id stays the same while the hand is tracked, and through gaps under 0.4 s.
 * landmarks are the 21 MediaPipe hand points (wrist first) normalized to the frame as the camera
 * sees it, z on the scale of x and negative toward the camera. worldLandmarks are in metres around
 * the hand centre. pointerX and pointerY (0..1) place the palm centre on the screen, mirrored so
 * that it follows the hand, from the area set with ufeel_set_hand_tracking_pointer_area().
 * velocityX and velocityY are in pointer units per second. fingerCurl is 0 for a straight finger,
 * 1 for a fully bent one. pinchStrength goes from 0 (thumb and index apart) to 1 (touching), and
 * isPinching follows it with hysteresis. pinchCount and swipeCount grow by one on each pinch and
 * swipe, so a caller that reads less often than frames arrive misses none. */
typedef struct
{
    int32_t id;
    int32_t handedness;
    float handednessScore;
    float presence;
    UFeelRect box;
    UFeelPoint3 landmarks[UFEEL_HAND_LANDMARK_COUNT];
    UFeelPoint3 worldLandmarks[UFEEL_HAND_LANDMARK_COUNT];
    float pointerX;
    float pointerY;
    float velocityX;
    float velocityY;
    int32_t gesture;
    float gestureScore;
    int32_t extendedFingers;
    float fingerCurl[UFEEL_HAND_FINGER_COUNT];
    float pinchStrength;
    int32_t isPinching;
    uint32_t pinchCount;
    int32_t lastSwipe;
    uint32_t swipeCount;
    int32_t feedback;
    float trackedSeconds;
} UFeelHand;

/** status is a UFeelHandTrackingStatus value. hands holds count hands, oldest first. */
typedef struct
{
    int32_t status;
    int32_t count;
    UFeelHand hands[UFEEL_HAND_MAX_COUNT];
} UFeelHandTrackingResult;

//? BODY

#define UFEEL_BODY_LANDMARK_COUNT 33

/** BODY_UNAVAILABLE means the frame was processed and holds no body with a visible shoulder. */
typedef enum
{
    UFEEL_BODY_TRACKING_STATUS_INTERNAL_ERROR = 0,
    UFEEL_BODY_TRACKING_STATUS_INVALID_PROCESSOR = 1,
    UFEEL_BODY_TRACKING_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_BODY_TRACKING_STATUS_FRAME_UNAVAILABLE = 4,
    UFEEL_BODY_TRACKING_STATUS_BODY_UNAVAILABLE = 5,
    UFEEL_BODY_TRACKING_STATUS_VALID = 7
} UFeelBodyTrackingStatus;

/** Bit flags telling how the player should move to keep the shoulders and arms tracked. The edges
 * are those of the mirrored camera view: LEFT_EDGE is the player's left. */
typedef enum
{
    UFEEL_BODY_FEEDBACK_NONE = 0,
    UFEEL_BODY_FEEDBACK_TOO_CLOSE = 1 << 0,
    UFEEL_BODY_FEEDBACK_TOO_FAR = 1 << 1,
    UFEEL_BODY_FEEDBACK_LEFT_EDGE = 1 << 2,
    UFEEL_BODY_FEEDBACK_RIGHT_EDGE = 1 << 3,
    UFEEL_BODY_FEEDBACK_TOP_EDGE = 1 << 4,
    UFEEL_BODY_FEEDBACK_BOTTOM_EDGE = 1 << 5
} UFeelBodyFeedback;

/** visibility (0..1) tells whether the point is inside the frame and not hidden. */
typedef struct
{
    float x;
    float y;
    float z;
    float visibility;
} UFeelBodyPoint;

/** One arm of the player. angle is in degrees from the shoulder in the picture, 0 hanging down, 90
 * straight out to its own side and 180 straight up. Past 180 or under 0 the arm crosses to the
 * other side of the body. bend is 0 for a straight elbow. visibility is that of the hand, or of
 * the elbow when only the elbow gives the angle. */
typedef struct
{
    float angle;
    float bend;
    float visibility;
} UFeelBodyArm;

/** The tracked body, the largest one of the frame. landmarks are the 33 MediaPipe pose points
 * (nose first) normalized to the frame as the camera sees it. worldLandmarks are in metres around
 * the hips. positionX and positionY (0..1) place the middle of the shoulders on the mirrored
 * picture. lean is the tilt of the shoulders in degrees, positive toward the player's right. */
typedef struct
{
    float presence;
    UFeelRect box;
    UFeelBodyPoint landmarks[UFEEL_BODY_LANDMARK_COUNT];
    UFeelBodyPoint worldLandmarks[UFEEL_BODY_LANDMARK_COUNT];
    float positionX;
    float positionY;
    float lean;
    UFeelBodyArm leftArm;
    UFeelBodyArm rightArm;
    int32_t feedback;
    float trackedSeconds;
} UFeelBody;

/** status is a UFeelBodyTrackingStatus value. body is zeroed unless it is VALID. */
typedef struct
{
    int32_t status;
    UFeelBody body;
} UFeelBodyTrackingResult;

//? FACE RECOGNITION

/** VALID means a remembered person is recognized. UNKNOWN means the face belongs to nobody
 * remembered. CHECKING means it is too early to tell. REMEMBERING means the face is being recorded
 * after ufeel_begin_remembering_face(). */
typedef enum
{
    UFEEL_FACE_RECOGNITION_STATUS_INTERNAL_ERROR = 0,
    UFEEL_FACE_RECOGNITION_STATUS_INVALID_PROCESSOR = 1,
    UFEEL_FACE_RECOGNITION_STATUS_UNSUPPORTED_FEATURE = 2,
    UFEEL_FACE_RECOGNITION_STATUS_FRAME_UNAVAILABLE = 4,
    UFEEL_FACE_RECOGNITION_STATUS_FACE_UNAVAILABLE = 5,
    UFEEL_FACE_RECOGNITION_STATUS_REMEMBERING = 6,
    UFEEL_FACE_RECOGNITION_STATUS_VALID = 7,
    UFEEL_FACE_RECOGNITION_STATUS_UNKNOWN = 8,
    UFEEL_FACE_RECOGNITION_STATUS_CHECKING = 9
} UFeelFaceRecognitionStatus;

/** status is a UFeelFaceRecognitionStatus value. personId is 0 unless it is VALID. similarity is
 * the cosine similarity of the last recognized face, 0 without one. rememberProgress goes from 0 to
 * 1 while REMEMBERING. face is zeroed without a face. */
typedef struct
{
    int32_t status;
    uint32_t personId;
    float similarity;
    float rememberProgress;
    UFeelRect face;
} UFeelFaceRecognitionResult;

/** Returns the library version, "MAJOR.MINOR.PATCH" with an optional "-PRERELEASE" suffix. The
 * string is static. */
UFEEL_API const char* ufeel_get_version(void);

/** Sends the library messages to callback instead of stderr, from any thread. NULL restores stderr.
 * Returns once no call to the previous callback runs, so the callback must not call this function.
 */
UFEEL_API void ufeel_set_log_callback(UFeelLogCallback callback, void* userData);

/** Creates a processor. utf8SpeechModelPath may be NULL or empty: speech-to-text then reports
 * UFEEL_STATUS_UNSUPPORTED_FEATURE. frameSource may be NULL for camera 0. Returns NULL if
 * initialization fails. Use ufeel_get_create_error() to get more information. */
UFEEL_API UFeelProcessor* ufeel_create(
    const char* utf8ModelDirectory,
    const char* utf8SpeechModelPath,
    const UFeelFrameSource* frameSource
);

/** Returns why the last ufeel_create() call on this thread returned NULL, "" after a success. The
 * string stays valid until the next ufeel_create() call on this thread. */
UFEEL_API const char* ufeel_get_create_error(void);

/** Sets features to the UFeelDetectionType flags this processor can run: built into the library
 * and, for speech-to-text, created with a speech model. Requesting other features returns
 * UFEEL_STATUS_UNSUPPORTED_FEATURE. */
UFEEL_API int32_t ufeel_get_supported_features(UFeelProcessor* processor, int32_t* features);

/** Destroys a processor created by ufeel_create(). Accepts NULL. */
UFEEL_API void ufeel_destroy(UFeelProcessor* processor);

/** Processes the requested features. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_update(UFeelProcessor* processor, int32_t detectionType);

/** Processes the requested features synchronously from frame. dataSize must be at least
 * stride * height bytes. The processor copies any frame data it retains. Returns a UFeelStatus
 * code. */
UFEEL_API int32_t
ufeel_update_from_frame(UFeelProcessor* processor, int32_t detectionType, const UFeelFrame* frame);

/** Processes the requested features on the frame from the last ufeel_update_frame() or
 * ufeel_set_frame() call, without capturing or copying it. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_update_from_current_frame(UFeelProcessor* processor, int32_t detectionType);
/** Captures the next camera frame. Returns a UFeelStatus code: UFEEL_STATUS_CAMERA_UNAVAILABLE
 * while the camera cannot be opened or stopped sending frames. The camera is then reopened, at most
 * once per second. */
UFEEL_API int32_t ufeel_update_frame(UFeelProcessor* processor);

/** Copies frame into processor-owned storage. dataSize must be at least stride * height bytes.
 * Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_set_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Returns a library-owned copy of the latest frame. It can be released with ufeel_free_frame(). */
UFEEL_API UFeelFrame* ufeel_get_frame(UFeelProcessor* processor);

/** Releases a frame returned by ufeel_get_frame(). Accepts NULL. */
UFEEL_API void ufeel_free_frame(UFeelFrame* frame);

/** Gets the latest frame's dimensions, stride, and required packed-buffer size without copying
 * pixel data. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_get_frame_info(UFeelProcessor* processor, UFeelFrame* info);

/** Copies the latest frame into caller-owned tightly packed storage. destinationSize must be at
 * least width * height * channels bytes. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_copy_frame(UFeelProcessor* processor, uint8_t* destination, int32_t destinationSize);

/** Converts the latest frame to BGRA in caller-owned storage. destinationRowBytes must be at least
 * width * 4, and the destination must hold destinationRowBytes * height bytes. Returns a
 * UFeelStatus code. */
UFEEL_API int32_t ufeel_copy_frame_bgra(
    UFeelProcessor* processor,
    uint8_t* destination,
    int32_t destinationRowBytes,
    int32_t width,
    int32_t height
);

/** Lists the cameras into a result created with ufeel_create_cameras_result(). Reusing a result
 * releases its previous list. */
UFEEL_API int32_t ufeel_get_cameras_result(UFeelProcessor* processor, UFeelCamerasResult* result);

/** Opens the camera with this id instead of the current one, NULL or "" for the camera of the frame
 * source. width and height 0 keep the camera's size. format is a UFeelCameraFormat value: MJPG
 * allows 720p and more at full frame rate on USB 2. Returns UFEEL_STATUS_INVALID_ARGUMENT when no
 * listed camera has this id, UFEEL_STATUS_INVALID_STATE when the frame source is not a camera. */
UFEEL_API int32_t ufeel_select_camera(
    UFeelProcessor* processor, const char* utf8Id, int32_t width, int32_t height, int32_t format
);

/** Create cameras results. */
UFEEL_API UFeelCamerasResult* ufeel_create_cameras_result(void);

/** Releases cameras result returned by ufeel_get_cameras_result(). Accepts NULL. */
UFEEL_API void ufeel_free_cameras_result(UFeelCamerasResult* cameras);

/** Updates emotion detection from the next camera frame. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_update_emotions(UFeelProcessor* processor);

/** Updates emotion detection synchronously from frame. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_update_emotions_from_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Retrieves emotion scores and status into a result created with ufeel_create_emotions_result().
 * Reusing a result releases its previously owned emotion data. May return
 * UFEEL_STATUS_NO_EMOTIONS or UFEEL_STATUS_INVALID_FRAME. */
UFEEL_API int32_t ufeel_get_emotions_result(UFeelProcessor* processor, UFeelEmotionsResult* result);

/** Processes the input frame for emotion detection and passes the result to the handler. The result
 * is only valid during the callback and is automatically freed afterward. */
UFEEL_API void ufeel_get_emotions_result_from_frame(
    UFeelProcessor* processor,
    const UFeelFrame* frame,
    void (*handler)(UFeelEmotionsResult* emotions)
);

/** Create emotion results. */
UFEEL_API UFeelEmotionsResult* ufeel_create_emotions_result(void);

/** Releases emotion results returned by ufeel_get_emotions_result(). Accepts NULL. */
UFEEL_API void ufeel_free_emotions_result(UFeelEmotionsResult* emotions);

/** Returns UFEEL_STATUS_EMOTION_CALIBRATION_FAILED when the emotion model does not export its
 * features. */
UFEEL_API int32_t ufeel_begin_emotion_calibration(UFeelProcessor* processor);

/** utf8Emotion is one of the model classes, case-insensitive. Samples start 1 second later.
 * Returns UFEEL_STATUS_INVALID_STATE when no calibration runs or the emotion is not a class. */
UFEEL_API int32_t
ufeel_set_emotion_calibration_target(UFeelProcessor* processor, const char* utf8Emotion);

/** On failure the previous emotion calibration stays active. */
UFEEL_API int32_t ufeel_finish_emotion_calibration(UFeelProcessor* processor);

/** Keeps the previous emotion calibration active. */
UFEEL_API int32_t ufeel_cancel_emotion_calibration(UFeelProcessor* processor);

/** Emotions come from the general model again. */
UFEEL_API int32_t ufeel_clear_emotion_calibration(UFeelProcessor* processor);

UFEEL_API int32_t ufeel_get_emotion_calibration_progress(
    UFeelProcessor* processor, UFeelEmotionCalibrationProgress* progress
);

UFEEL_API int32_t ufeel_get_emotion_calibration_diagnostics(
    UFeelProcessor* processor, UFeelEmotionCalibrationDiagnostics* diagnostics
);

UFEEL_API int32_t
ufeel_save_emotion_calibration_profile(UFeelProcessor* processor, const char* utf8Path);

/** Returns UFEEL_STATUS_EMOTION_PROFILE_FAILED for a profile recorded with another emotion model.
 */
UFEEL_API int32_t
ufeel_load_emotion_calibration_profile(UFeelProcessor* processor, const char* utf8Path);

/** Updates eye tracking from the next camera frame. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_update_eye_tracking(UFeelProcessor* processor);

/** Updates eye tracking synchronously from frame. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_update_eye_tracking_from_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Begins eye tracking calibration. */
UFEEL_API int32_t ufeel_begin_eye_tracking_calibration(UFeelProcessor* processor);

/** Sets the screen coordinate currently being used as the eye tracking calibration target. */
UFEEL_API int32_t
ufeel_set_eye_tracking_calibration_target(UFeelProcessor* processor, float screenX, float screenY);

/** Fits and activates the eye tracking calibration model. */
UFEEL_API int32_t ufeel_finish_eye_tracking_calibration(UFeelProcessor* processor);

/** Aborts eye tracking calibration without activating the unfinished model. */
UFEEL_API int32_t ufeel_cancel_eye_tracking_calibration(UFeelProcessor* processor);

/** Removes the active calibration, so there is no screen position until the next one. */
UFEEL_API int32_t ufeel_clear_eye_tracking_calibration(UFeelProcessor* processor);

/** Sets how much head rotation adds to the gaze direction: 0 = eyes only (default), 1 = eyes and
 * head. */
UFEEL_API int32_t ufeel_set_eye_tracking_head_weight(UFeelProcessor* processor, float weight);

/** Tells eye tracking that the player is looking at screenX, screenY (0..1) now, for example at a
 * target they just selected. Later estimates around it are corrected toward it until the next
 * calibration. Targets spread over the screen also correct the whole screen.
 * Returns UFEEL_STATUS_INVALID_STATE without a calibration or an estimate from the last 0.5 s. */
UFEEL_API int32_t
ufeel_correct_eye_tracking_drift(UFeelProcessor* processor, float screenX, float screenY);

/** Removes the corrections made by ufeel_correct_eye_tracking_drift(). */
UFEEL_API int32_t ufeel_reset_eye_tracking_drift_correction(UFeelProcessor* processor);

/** Retrieves the latest eye_tracking estimate and its validity status. */
UFEEL_API int32_t
ufeel_get_eye_tracking_result(UFeelProcessor* processor, UFeelEyeTrackingResult* result);

/** Processes the input frame for eye tracking detection and passes the result to the handler. The
 * result is only valid during the callback and is automatically freed afterward. */
UFEEL_API void ufeel_get_eye_tracking_result_from_frame(
    UFeelProcessor* processor,
    const UFeelFrame* frame,
    void (*handler)(UFeelEyeTrackingResult* eye_tracking)
);

/** Retrieves progress for the current eye tracking calibration session. */
UFEEL_API int32_t ufeel_get_eye_tracking_calibration_progress(
    UFeelProcessor* processor, UFeelEyeTrackingCalibrationProgress* progress
);

/** Retrieves diagnostic measurements from eye tracking calibration. */
UFEEL_API int32_t ufeel_get_eye_tracking_calibration_diagnostics(
    UFeelProcessor* processor, UFeelEyeTrackingCalibrationDiagnostics* diagnostics
);

/** Saves the active eye tracking calibration profile to a UTF-8 file path. */
UFEEL_API int32_t
ufeel_save_eye_tracking_calibration_profile(UFeelProcessor* processor, const char* utf8Path);

/** Loads an eye tracking calibration profile from a UTF-8 file path. */
UFEEL_API int32_t
ufeel_load_eye_tracking_calibration_profile(UFeelProcessor* processor, const char* utf8Path);

/** Create eye tracking results. */
UFEEL_API UFeelEyeTrackingResult* ufeel_create_eye_tracking_result(void);

/** Releases eye-tracking results returned by ufeel_get_eye_tracking_result(). Accepts NULL. */
UFEEL_API void ufeel_free_eye_tracking_result(UFeelEyeTrackingResult* eyetracking);

/** Updates speech-to-text from the latest captured audio. Returns a UFeelStatus code. */
UFEEL_API int32_t ufeel_update_speech_to_text(UFeelProcessor* processor);

/** Enables or disables speech-to-text processing. */
UFEEL_API int32_t ufeel_set_speech_to_text_enabled(UFeelProcessor* processor, int32_t enabled);

/** Restricts recognition to these phrases, lowercase words of the speech model. Speech that
 * matches none of them gives no text. count 0 restores free dictation. Words missing from the
 * model are ignored. Returns UFEEL_STATUS_INVALID_ARGUMENT when no phrase can be recognized. */
UFEEL_API int32_t ufeel_set_speech_vocabulary(
    UFeelProcessor* processor, const char* const* utf8Phrases, int32_t count
);

/** Sets how long a recognized text stays in the result after it was heard. */
UFEEL_API int32_t ufeel_set_speech_clear_delay(UFeelProcessor* processor, int32_t milliseconds);

/** Replaces the speech model, e.g. to change the language, without recreating the processor. The
 * model loads in the calling thread, a running capture only pauses for the swap. The vocabulary
 * is cleared. Returns UFEEL_STATUS_INVALID_ARGUMENT when the model cannot be loaded (the current
 * one stays), UFEEL_STATUS_UNSUPPORTED_FEATURE for a processor created without a speech model. */
UFEEL_API int32_t
ufeel_set_speech_model(UFeelProcessor* processor, const char* utf8SpeechModelPath);

/** Retrieves speech and status into a result created with
 * ufeel_create_speech_to_text_result(). Reusing a result releases its previous string. */
UFEEL_API int32_t
ufeel_get_speech_to_text_result(UFeelProcessor* processor, UFeelSpeechToTextResult* result);

/** Create speech results. */
UFEEL_API UFeelSpeechToTextResult* ufeel_create_speech_to_text_result(void);

/** Releases speech result returned by ufeel_get_speech_to_text_result(). Accepts NULL. */
UFEEL_API void ufeel_free_speech_to_text_result(UFeelSpeechToTextResult* speech);

/** Takes the oldest queued utterance event into a result created with
 * ufeel_create_speech_utterance(). Returns UFEEL_STATUS_OK with an event, UFEEL_STATUS_NO_SPEECH
 * when none is queued. The queue keeps the 32 latest events and is cleared by
 * ufeel_set_speech_model(). Reusing a result releases its previous payload. */
UFEEL_API int32_t
ufeel_poll_speech_utterance(UFeelProcessor* processor, UFeelSpeechUtterance* utterance);

/** Create speech utterances. */
UFEEL_API UFeelSpeechUtterance* ufeel_create_speech_utterance(void);

/** Releases an utterance returned by ufeel_poll_speech_utterance(). Accepts NULL. */
UFEEL_API void ufeel_free_speech_utterance(UFeelSpeechUtterance* utterance);

/** Sets the end-of-utterance detection, kept across model changes. */
UFEEL_API int32_t
ufeel_set_speech_endpointer(UFeelProcessor* processor, const UFeelSpeechEndpointer* endpointer);

/** Sets known to 1 when the current speech model can recognize this lowercase word, else 0. */
UFEEL_API int32_t
ufeel_is_speech_word_known(UFeelProcessor* processor, const char* utf8Word, int32_t* known);

/** Lists the microphones into a result created with ufeel_create_microphones_result(). Rescanning
 * restarts a running capture. Reusing a result releases its previous list. */
UFEEL_API int32_t
ufeel_get_microphones_result(UFeelProcessor* processor, UFeelMicrophonesResult* result);

/** Selects the speech-to-text microphone by id, NULL or "" for the default one. A running capture
 * restarts on it. Returns UFEEL_STATUS_INVALID_ARGUMENT when no such microphone is listed. */
UFEEL_API int32_t ufeel_set_microphone(UFeelProcessor* processor, const char* utf8Id);

/** Sets changed to 1 once after a microphone was added or removed, or the system default changed,
 * else 0. On Linux, always 0 without a PulseAudio or PipeWire server. */
UFEEL_API int32_t ufeel_get_microphones_changed(UFeelProcessor* processor, int32_t* changed);

/** Create microphones results. */
UFEEL_API UFeelMicrophonesResult* ufeel_create_microphones_result(void);

/** Releases microphones result returned by ufeel_get_microphones_result(). Accepts NULL. */
UFEEL_API void ufeel_free_microphones_result(UFeelMicrophonesResult* microphones);

/** Updates heart rate. Returns a UFeelStatus code, including UFEEL_STATUS_NO_HEARTRATE. */
UFEEL_API int32_t ufeel_update_heart_rate(UFeelProcessor* processor);

/** Accepts watch heart-rate packets only when they carry this code, and only from the first watch
 * that sends it until it is silent for 12 seconds. NULL or "" accepts every packet. Returns
 * UFEEL_STATUS_INVALID_ARGUMENT for a code longer than 16 bytes or holding ':'. */
UFEEL_API int32_t
ufeel_set_heart_rate_pairing_code(UFeelProcessor* processor, const char* utf8Code);

/** Sets rmssdMilliseconds to the heart-rate variability (RMSSD of the RR intervals of the last
 * minute), a stress signal: it drops under stress. Returns UFEEL_STATUS_NO_HEARTRATE when the
 * current source sends no RR intervals (only Bluetooth straps and watches do) or too few. */
UFEEL_API int32_t
ufeel_get_heart_rate_variability(UFeelProcessor* processor, float* rmssdMilliseconds);

/** Fetches and returns the current heartrate and its validity status. */
UFEEL_API int32_t
ufeel_get_heart_rate_result(UFeelProcessor* processor, UFeelHeartRateResult* result);

/** Create heartrate results. */
UFEEL_API UFeelHeartRateResult* ufeel_create_heart_rate_result(void);

/** Releases heart-rate result returned by ufeel_get_heart_rate_result(). Accepts NULL. */
UFEEL_API void ufeel_free_heart_rate_result(UFeelHeartRateResult* heartrate);

/** Updates hand tracking from the next camera frame. Returns UFEEL_STATUS_NO_HAND_TRACKING when
 * the frame holds no hand. */
UFEEL_API int32_t ufeel_update_hand_tracking(UFeelProcessor* processor);

/** Updates hand tracking synchronously from frame. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_update_hand_tracking_from_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Copies the latest hands into result. Returns UFEEL_STATUS_NO_HAND_TRACKING without a hand. */
UFEEL_API int32_t
ufeel_get_hand_tracking_result(UFeelProcessor* processor, UFeelHandTrackingResult* result);

/** Tracks at most count hands, 1 or 2 (the default). */
UFEEL_API int32_t ufeel_set_hand_tracking_max_hands(UFeelProcessor* processor, int32_t count);

/** Sets the part of the mirrored camera view, normalized with the origin at the top-left corner,
 * that covers the whole screen for the pointer. The default leaves a margin so that the arm can
 * rest: x 0.15, y 0.1, width 0.7, height 0.6. The area must lie inside 0..1. */
UFEEL_API int32_t ufeel_set_hand_tracking_pointer_area(UFeelProcessor* processor, UFeelRect area);

/** Create hand tracking results. */
UFEEL_API UFeelHandTrackingResult* ufeel_create_hand_tracking_result(void);

/** Releases a hand tracking result. Accepts NULL. */
UFEEL_API void ufeel_free_hand_tracking_result(UFeelHandTrackingResult* result);

/** Updates body tracking from the next camera frame. Returns UFEEL_STATUS_NO_BODY_TRACKING when
 * the frame holds no body. */
UFEEL_API int32_t ufeel_update_body_tracking(UFeelProcessor* processor);

/** Updates body tracking synchronously from frame. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_update_body_tracking_from_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Copies the latest body into result. Returns UFEEL_STATUS_NO_BODY_TRACKING without a body. */
UFEEL_API int32_t
ufeel_get_body_tracking_result(UFeelProcessor* processor, UFeelBodyTrackingResult* result);

/** Create body tracking results. */
UFEEL_API UFeelBodyTrackingResult* ufeel_create_body_tracking_result(void);

/** Releases a body tracking result. Accepts NULL. */
UFEEL_API void ufeel_free_body_tracking_result(UFeelBodyTrackingResult* result);

/** Updates face recognition from the next camera frame. Returns UFEEL_STATUS_NO_FACE_RECOGNITION
 * unless a remembered person is recognized. While one is, emotions, eye tracking and body tracking
 * prefer that person over the others in view. A recognition takes several updates. */
UFEEL_API int32_t ufeel_update_face_recognition(UFeelProcessor* processor);

/** Updates face recognition synchronously from frame. Returns a UFeelStatus code. */
UFEEL_API int32_t
ufeel_update_face_recognition_from_frame(UFeelProcessor* processor, const UFeelFrame* frame);

/** Copies the latest recognition into result. Returns UFEEL_STATUS_NO_FACE_RECOGNITION unless a
 * remembered person is recognized. */
UFEEL_API int32_t
ufeel_get_face_recognition_result(UFeelProcessor* processor, UFeelFaceRecognitionResult* result);

/** Create face recognition results. */
UFEEL_API UFeelFaceRecognitionResult* ufeel_create_face_recognition_result(void);

/** Releases a face recognition result. Accepts NULL. */
UFEEL_API void ufeel_free_face_recognition_result(UFeelFaceRecognitionResult* result);

/** Records the closest face over the next updates, until the status is VALID with the id of the
 * person. A face that is already remembered keeps its id. Ask the person first, this is biometric
 * data. */
UFEEL_API int32_t ufeel_begin_remembering_face(UFeelProcessor* processor);

UFEEL_API int32_t ufeel_cancel_remembering_face(UFeelProcessor* processor);

/** Copies the ids of the remembered people, up to capacity, and sets count to their total number.
 * ids can be NULL when capacity is 0. The id of a forgotten person is not used again while
 * other people are remembered. */
UFEEL_API int32_t
ufeel_get_people(UFeelProcessor* processor, uint32_t* ids, int32_t capacity, int32_t* count);

/** Returns UFEEL_STATUS_INVALID_ARGUMENT for an unknown id. The people file is unchanged until
 * ufeel_save_people(). */
UFEEL_API int32_t ufeel_forget_person(UFeelProcessor* processor, uint32_t personId);

/** The people file is unchanged until ufeel_save_people(). */
UFEEL_API int32_t ufeel_forget_everyone(UFeelProcessor* processor);

/** Writes the remembered faces as numbers, without pictures, in a file only the current user can
 * read. */
UFEEL_API int32_t ufeel_save_people(UFeelProcessor* processor, const char* utf8Path);

/** Replaces the remembered people. Returns UFEEL_STATUS_PEOPLE_FILE_FAILED for a file that is
 * missing, damaged or recorded with another recognition model. */
UFEEL_API int32_t ufeel_load_people(UFeelProcessor* processor, const char* utf8Path);

#ifdef __cplusplus
}
#endif

#endif

// NOLINTEND
