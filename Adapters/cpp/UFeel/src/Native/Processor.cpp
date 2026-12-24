#include "ufeel/Native/Processor.hpp"

#include "ufeel.h"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/Frame.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Native/Error.hpp"
#include "ufeel/Native/Version.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace ufeel
{

namespace
{

template <auto Free> struct NativeDeleter
{
    template <typename Result>
    void operator()(
        Result* result
    ) const noexcept
    {
        Free(result);
    }
};

template <auto Create, auto Free> auto createNativeResult()
{
    using Result = std::remove_pointer_t<decltype(Create())>;

    std::unique_ptr<Result, NativeDeleter<Free>> result(Create());
    if (!result)
    {
        throw std::bad_alloc();
    }
    return result;
}

auto malformed(
    std::string_view operation, std::string_view reason
) -> Error
{
    return {Status::InternalError, operation, reason};
}

constexpr auto isKnown(
    Status status
) -> bool
{
    switch (status)
    {
    case Status::Ok:
    case Status::NoEmotions:
    case Status::NoEyeTracking:
    case Status::NoSpeech:
    case Status::NoHeartRate:
    case Status::NoHandTracking:
    case Status::NoBodyTracking:
    case Status::NoFaceRecognition:
    case Status::PeopleFileFailed:
    case Status::InvalidArgument:
    case Status::InvalidState:
    case Status::EyeTrackingCalibrationFailed:
    case Status::EyeTrackingProfileFailed:
    case Status::InternalError:
    case Status::InvalidProcessor:
    case Status::InvalidFrame:
    case Status::UnsupportedFeature:
    case Status::EmotionCalibrationFailed:
    case Status::EmotionProfileFailed:
    case Status::CameraUnavailable:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    EmotionStatus status
) -> bool
{
    switch (status)
    {
    case EmotionStatus::FaceUnavailable:
    case EmotionStatus::Valid:
    case EmotionStatus::FrameUnavailable:
    case EmotionStatus::InvalidProcessor:
    case EmotionStatus::InternalError:
    case EmotionStatus::UnsupportedFeature:
    case EmotionStatus::NoEmotion:
    case EmotionStatus::Calibrating:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    EyeTrackingStatus status
) -> bool
{
    switch (status)
    {
    case EyeTrackingStatus::UnsupportedFeature:
    case EyeTrackingStatus::NotCalibrated:
    case EyeTrackingStatus::FaceUnavailable:
    case EyeTrackingStatus::LowQuality:
    case EyeTrackingStatus::Calibrating:
    case EyeTrackingStatus::Valid:
    case EyeTrackingStatus::Disabled:
    case EyeTrackingStatus::FrameUnavailable:
    case EyeTrackingStatus::InvalidProcessor:
    case EyeTrackingStatus::InternalError:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    SpeechToTextStatus status
) -> bool
{
    switch (status)
    {
    case SpeechToTextStatus::InternalError:
    case SpeechToTextStatus::UnsupportedFeature:
    case SpeechToTextStatus::Disabled:
    case SpeechToTextStatus::NoSpeech:
    case SpeechToTextStatus::Valid:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    HeartRateStatus status
) -> bool
{
    switch (status)
    {
    case HeartRateStatus::InternalError:
    case HeartRateStatus::UnsupportedFeature:
    case HeartRateStatus::JsonParseError:
    case HeartRateStatus::JsonParseOutOfRange:
    case HeartRateStatus::RequestFailed:
    case HeartRateStatus::Valid:
    case HeartRateStatus::NoData:
    case HeartRateStatus::WrongPairingCode:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    HandTrackingStatus status
) -> bool
{
    switch (status)
    {
    case HandTrackingStatus::InternalError:
    case HandTrackingStatus::InvalidProcessor:
    case HandTrackingStatus::UnsupportedFeature:
    case HandTrackingStatus::FrameUnavailable:
    case HandTrackingStatus::HandUnavailable:
    case HandTrackingStatus::Valid:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    BodyTrackingStatus status
) -> bool
{
    switch (status)
    {
    case BodyTrackingStatus::InternalError:
    case BodyTrackingStatus::InvalidProcessor:
    case BodyTrackingStatus::UnsupportedFeature:
    case BodyTrackingStatus::FrameUnavailable:
    case BodyTrackingStatus::BodyUnavailable:
    case BodyTrackingStatus::Valid:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    AffectSource source
) -> bool
{
    switch (source)
    {
    case AffectSource::None:
    case AffectSource::Emotions:
    case AffectSource::Model:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    FaceRecognitionStatus status
) -> bool
{
    switch (status)
    {
    case FaceRecognitionStatus::InternalError:
    case FaceRecognitionStatus::InvalidProcessor:
    case FaceRecognitionStatus::UnsupportedFeature:
    case FaceRecognitionStatus::FrameUnavailable:
    case FaceRecognitionStatus::FaceUnavailable:
    case FaceRecognitionStatus::Remembering:
    case FaceRecognitionStatus::Valid:
    case FaceRecognitionStatus::Unknown:
    case FaceRecognitionStatus::Checking:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    HandGesture gesture
) -> bool
{
    switch (gesture)
    {
    case HandGesture::None:
    case HandGesture::Fist:
    case HandGesture::OpenPalm:
    case HandGesture::PointingUp:
    case HandGesture::ThumbDown:
    case HandGesture::ThumbUp:
    case HandGesture::Victory:
    case HandGesture::ILoveYou:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    HandSwipe swipe
) -> bool
{
    switch (swipe)
    {
    case HandSwipe::None:
    case HandSwipe::Left:
    case HandSwipe::Right:
    case HandSwipe::Up:
    case HandSwipe::Down:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    EyeTrackingCalibrationFailureReason reason
) -> bool
{
    switch (reason)
    {
    case EyeTrackingCalibrationFailureReason::None:
    case EyeTrackingCalibrationFailureReason::NotCalibrating:
    case EyeTrackingCalibrationFailureReason::TooFewValidTargets:
    case EyeTrackingCalibrationFailureReason::InsufficientSamples:
    case EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage:
    case EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage:
    case EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage:
    case EyeTrackingCalibrationFailureReason::RegressionFailed:
    case EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded:
    case EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded:
    case EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult:
        return true;
    }
    return false;
}

constexpr auto isKnown(
    EmotionCalibrationFailureReason reason
) -> bool
{
    switch (reason)
    {
    case EmotionCalibrationFailureReason::None:
    case EmotionCalibrationFailureReason::NotCalibrating:
    case EmotionCalibrationFailureReason::UnsupportedModel:
    case EmotionCalibrationFailureReason::MissingEmotions:
    case EmotionCalibrationFailureReason::InsufficientSamples:
    case EmotionCalibrationFailureReason::SolveFailed:
    case EmotionCalibrationFailureReason::IndistinctExpressions:
        return true;
    }
    return false;
}

template <typename Enum>
auto knownValue(
    std::int32_t value
) -> std::optional<Enum>
{
    if (std::in_range<std::underlying_type_t<Enum>>(value))
    {
        const auto candidate = static_cast<Enum>(value);
        if (isKnown(candidate))
        {
            return candidate;
        }
    }
    return std::nullopt;
}

template <typename Enum>
auto knownOr(
    std::int32_t value, Enum fallback
) -> Enum
{
    return knownValue<Enum>(value).value_or(fallback);
}

template <typename Enum>
auto toKnown(
    std::int32_t value, std::string_view operation, std::string_view field
) -> Enum
{
    if (const auto known = knownValue<Enum>(value))
    {
        return *known;
    }

    throw malformed(
        operation, std::string("unknown ").append(field).append(" ").append(std::to_string(value))
    );
}

auto checkStatus(
    std::int32_t native, std::string_view operation
) -> Status
{
    return toKnown<Status>(native, operation, "status");
}

void throwUnless(
    Status status, std::string_view operation, Status accepted = Status::Ok
)
{
    if (status != Status::Ok && status != accepted)
    {
        throw Error(status, operation);
    }
}

void require(
    std::int32_t native, std::string_view operation, Status accepted = Status::Ok
)
{
    throwUnless(checkStatus(native, operation), operation, accepted);
}

auto trueUnless(
    std::int32_t native, std::string_view operation, Status failure
) -> bool
{
    const Status status = checkStatus(native, operation);
    if (status == failure)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

auto toUtf8(
    const std::filesystem::path& path
) -> std::string
{
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

void requirePath(
    const std::filesystem::path& path, std::string_view description
)
{
    if (path.empty())
    {
        throw std::invalid_argument(
            std::string("A non-empty ").append(description).append(" is required.")
        );
    }
}

auto toNative(
    FrameSourceKind kind
) -> std::int32_t
{
    switch (kind)
    {
    case FrameSourceKind::Camera:
        return UFEEL_FRAME_SOURCE_CAMERA;
    case FrameSourceKind::VideoFile:
        return UFEEL_FRAME_SOURCE_VIDEO_FILE;
    case FrameSourceKind::External:
        return UFEEL_FRAME_SOURCE_EXTERNAL;
    }
    throw std::invalid_argument("Unknown frame source.");
}

auto createNative(
    const std::filesystem::path& modelDirectory,
    const std::filesystem::path& speechModelPath,
    const FrameSource& frameSource
) -> UFeelProcessor*
{
    requirePath(modelDirectory, "model directory");
    if (frameSource.kind == FrameSourceKind::VideoFile)
    {
        requirePath(frameSource.videoPath, "video file path");
    }
    requireCompatibleNativeVersion();

    const std::string models = toUtf8(modelDirectory);
    const std::string videoPath = toUtf8(frameSource.videoPath);
    const UFeelFrameSource source{
        .kind = toNative(frameSource.kind),
        .cameraIndex = frameSource.cameraIndex,
        .utf8VideoPath = videoPath.c_str(),
        .loop = frameSource.loop ? 1 : 0,
    };
    auto* handle = ufeel_create(models.c_str(), toUtf8(speechModelPath).c_str(), &source);
    if (handle == nullptr)
    {
        throw Error(Status::InternalError, "create the native processor", ufeel_get_create_error());
    }
    return handle;
}

template <typename Item>
auto items(
    Item* data, std::int32_t count, std::string_view operation
) -> std::span<const Item>
{
    if (count < 0 || (count > 0 && data == nullptr))
    {
        throw malformed(operation, "invalid item buffer");
    }
    return {data, static_cast<std::size_t>(count)};
}

} // namespace

void Processor::Destroy::operator()(
    UFeelProcessor* handle
) const noexcept
{
    ufeel_destroy(handle);
}

Processor::Processor(
    const PackageLayout& layout, const FrameSource& frameSource
)
    : Processor(layout.modelDirectory, layout.speechModelPath, frameSource)
{
}

Processor::Processor(
    const std::filesystem::path& modelDirectory,
    const std::filesystem::path& speechModelPath,
    const FrameSource& frameSource
)
    : Processor(createNative(modelDirectory, speechModelPath, frameSource), frameSource.kind)
{
}

Processor::Processor(
    UFeelProcessor* handle, FrameSourceKind frameSource
)
    : handle_(handle)
    , frameSource_(frameSource)
{
}

auto Processor::adopt(
    UFeelProcessor* handle, FrameSourceKind frameSource
) -> Processor
{
    if (handle == nullptr)
    {
        throw std::invalid_argument("Cannot adopt a null UFeel processor.");
    }
    return {handle, frameSource};
}

auto Processor::frameSource() const -> FrameSourceKind
{
    return frameSource_;
}

auto Processor::supportedFeatures() -> DetectionType
{
    std::int32_t features = 0;
    require(ufeel_get_supported_features(handle(), &features), "read the supported features");
    return static_cast<DetectionType>(features) & allDetectionTypes;
}

auto Processor::handle() const -> UFeelProcessor*
{
    if (!handle_)
    {
        throw std::logic_error("The UFeel processor was moved from.");
    }
    return handle_.get();
}

auto Processor::update(
    DetectionType features
) -> Status
{
    return checkStatus(
        ufeel_update(handle(), static_cast<std::int32_t>(features)), "update the processor"
    );
}

auto Processor::updateFromFrame(
    DetectionType features, const Frame& frame
) -> Status
{
    const UFeelFrame native{
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): input frames are only read
        .data = const_cast<std::uint8_t*>(frame.data.data()),
        .width = frame.width,
        .height = frame.height,
        .channels = frame.channels,
        .stride = frame.stride,
        .dataSize = frame.data.size(),
    };

    return checkStatus(
        ufeel_update_from_frame(handle(), static_cast<std::int32_t>(features), &native),
        "update the processor from a frame"
    );
}

auto Processor::setFrame(
    const Frame& frame
) -> Status
{
    const UFeelFrame native{
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): input frames are only read
        .data = const_cast<std::uint8_t*>(frame.data.data()),
        .width = frame.width,
        .height = frame.height,
        .channels = frame.channels,
        .stride = frame.stride,
        .dataSize = frame.data.size(),
    };

    return checkStatus(ufeel_set_frame(handle(), &native), "set the current frame");
}

auto Processor::updateFromCurrentFrame(
    DetectionType features
) -> Status
{
    return checkStatus(
        ufeel_update_from_current_frame(handle(), static_cast<std::int32_t>(features)),
        "update the processor from the current frame"
    );
}

auto Processor::updateFrame() -> Status
{
    return checkStatus(ufeel_update_frame(handle()), "capture a camera frame");
}

auto Processor::frameSize() -> std::optional<FrameSize>
{
    UFeelFrame info{};
    if (checkStatus(ufeel_get_frame_info(handle(), &info), "read the frame size") != Status::Ok ||
        info.width <= 0 || info.height <= 0)
    {
        return std::nullopt;
    }
    return FrameSize{.width = info.width, .height = info.height};
}

auto Processor::copyFrame(
    Frame& destination
) -> bool
{
    UFeelFrame info{};
    if (checkStatus(ufeel_get_frame_info(handle(), &info), "read the frame size") != Status::Ok ||
        info.width <= 0 || info.height <= 0 || info.channels <= 0 || info.stride <= 0)
    {
        return false;
    }

    const auto expectedSize =
        static_cast<std::uint64_t>(info.stride) * static_cast<std::uint64_t>(info.height);
    constexpr auto maximumSize =
        static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max());
    if (info.dataSize < expectedSize || info.dataSize > maximumSize)
    {
        return false;
    }

    destination.data.resize(static_cast<std::size_t>(info.dataSize));
    destination.width = info.width;
    destination.height = info.height;
    destination.channels = info.channels;
    destination.stride = info.stride;

    return checkStatus(
               ufeel_copy_frame(
                   handle(), destination.data.data(), static_cast<std::int32_t>(info.dataSize)
               ),
               "copy the frame"
           ) == Status::Ok;
}

auto Processor::copyFrameBgra(
    std::span<std::uint8_t> destination, int rowBytes, FrameSize size
) -> bool
{
    constexpr std::int64_t bytesPerPixel = 4;
    if (size.width <= 0 || size.height <= 0 ||
        static_cast<std::int64_t>(rowBytes) <
            static_cast<std::int64_t>(size.width) * bytesPerPixel ||
        destination.size() <
            static_cast<std::size_t>(rowBytes) * static_cast<std::size_t>(size.height))
    {
        throw std::invalid_argument(
            "The BGRA destination needs rowBytes >= width * 4 and rowBytes * height bytes."
        );
    }

    return checkStatus(
               ufeel_copy_frame_bgra(
                   handle(), destination.data(), rowBytes, size.width, size.height
               ),
               "copy the frame as BGRA"
           ) == Status::Ok;
}

auto Processor::emotions() -> EmotionResult
{
    constexpr std::string_view operation = "retrieve emotion estimates";

    const auto result =
        createNativeResult<ufeel_create_emotions_result, ufeel_free_emotions_result>();
    const Status status = checkStatus(ufeel_get_emotions_result(handle(), result.get()), operation);
    if (status != Status::NoEmotions && status != Status::InvalidFrame)
    {
        throwUnless(status, operation);
    }

    EmotionResult emotions{
        .status = toKnown<EmotionStatus>(result->status, operation, "emotion status"),
        .scores = {},
    };
    for (const UFeelPair& pair : items(result->emotions, result->count, operation))
    {
        if (pair.name == nullptr)
        {
            throw malformed(operation, "null emotion label");
        }
        emotions.scores.insert_or_assign(pair.name, pair.value);
    }
    for (const UFeelPair& pair : items(result->scores, result->scoreCount, operation))
    {
        if (pair.name == nullptr)
        {
            throw malformed(operation, "null emotion label");
        }
        emotions.probabilities.insert_or_assign(pair.name, pair.value);
    }
    if (result->hasFace != 0)
    {
        emotions.face = FaceBox{
            .x = result->face.x,
            .y = result->face.y,
            .width = result->face.width,
            .height = result->face.height,
        };
    }
    const auto source = toKnown<AffectSource>(result->affect.source, operation, "affect source");
    if (source != AffectSource::None)
    {
        emotions.affect = Affect{
            .valence = result->affect.valence,
            .arousal = result->affect.arousal,
            .source = source,
        };
    }
    return emotions;
}

auto Processor::eyeTracking() -> EyeTrackingResult
{
    constexpr std::string_view operation = "retrieve the gaze estimate";

    UFeelEyeTrackingResult native{};
    require(ufeel_get_eye_tracking_result(handle(), &native), operation, Status::NoEyeTracking);

    return {
        .status = toKnown<EyeTrackingStatus>(native.status, operation, "eye-tracking status"),
        .estimatedX = native.x,
        .estimatedY = native.y,
        .recordedX = native.recordedX,
        .recordedY = native.recordedY,
        .confidence = native.confidence,
        .directions = static_cast<EyeTrackingDirection>(native.directions),
        .gazeX = native.gazeX,
        .gazeY = native.gazeY,
        .leftOpenness = native.leftOpenness,
        .rightOpenness = native.rightOpenness,
        .eyeState = static_cast<EyeState>(native.eyeState),
        .blinkCount = native.blinkCount,
        .eyesClosedSeconds = native.eyesClosedSeconds,
    };
}

auto Processor::speechToText() -> SpeechToTextResult
{
    constexpr std::string_view operation = "retrieve the speech-to-text result";

    const auto result =
        createNativeResult<ufeel_create_speech_to_text_result, ufeel_free_speech_to_text_result>();
    require(ufeel_get_speech_to_text_result(handle(), result.get()), operation, Status::NoSpeech);
    const auto status = toKnown<SpeechToTextStatus>(result->status, operation, "speech status");
    if (status == SpeechToTextStatus::UnsupportedFeature)
    {
        return {.status = status, .text = {}};
    }
    if (result->speech == nullptr)
    {
        throw malformed(operation, "no text buffer");
    }

    return {.status = status, .text = result->speech};
}

auto Processor::heartRate() -> HeartRateResult
{
    constexpr std::string_view operation = "retrieve the heart rate";

    UFeelHeartRateResult native{};
    require(ufeel_get_heart_rate_result(handle(), &native), operation, Status::NoHeartRate);

    const auto status = toKnown<HeartRateStatus>(native.status, operation, "heart-rate status");
    if (status == HeartRateStatus::UnsupportedFeature)
    {
        return {.status = status, .bpm = 0, .variabilityMilliseconds = std::nullopt};
    }

    float rmssd = 0.0F;
    const Status variability = checkStatus(
        ufeel_get_heart_rate_variability(handle(), &rmssd), "retrieve the heart-rate variability"
    );
    throwUnless(variability, "retrieve the heart-rate variability", Status::NoHeartRate);

    return {
        .status = status,
        .bpm = native.bpm,
        .variabilityMilliseconds =
            variability == Status::Ok ? std::optional<float>(rmssd) : std::nullopt,
    };
}

auto Processor::handTracking() -> HandTrackingResult
{
    constexpr std::string_view operation = "retrieve the hands";

    UFeelHandTrackingResult native{};
    const Status status = checkStatus(ufeel_get_hand_tracking_result(handle(), &native), operation);
    if (status == Status::UnsupportedFeature)
    {
        return {.status = HandTrackingStatus::UnsupportedFeature, .hands = {}};
    }
    throwUnless(status, operation, Status::NoHandTracking);

    HandTrackingResult result{
        .status = toKnown<HandTrackingStatus>(native.status, operation, "hand-tracking status"),
        .hands = {},
    };
    const auto count = std::clamp(native.count, 0, UFEEL_HAND_MAX_COUNT);
    for (const auto& source : std::span(native.hands).first(static_cast<std::size_t>(count)))
    {
        Hand hand{
            .id = source.id,
            .handedness =
                source.handedness == UFEEL_HANDEDNESS_LEFT ? Handedness::Left : Handedness::Right,
            .handednessScore = source.handednessScore,
            .presence = source.presence,
            .box =
                {.x = source.box.x,
                 .y = source.box.y,
                 .width = source.box.width,
                 .height = source.box.height},
            .pointerX = source.pointerX,
            .pointerY = source.pointerY,
            .velocityX = source.velocityX,
            .velocityY = source.velocityY,
            .gesture = knownOr(source.gesture, HandGesture::None),
            .gestureScore = source.gestureScore,
            .extendedFingers = static_cast<HandFingers>(source.extendedFingers & 0x1F),
            .pinchStrength = source.pinchStrength,
            .pinching = source.isPinching != 0,
            .pinchCount = source.pinchCount,
            .lastSwipe = knownOr(source.lastSwipe, HandSwipe::None),
            .swipeCount = source.swipeCount,
            .feedback = static_cast<HandFeedback>(source.feedback & 0x3F),
            .trackedSeconds = source.trackedSeconds,
        };
        std::ranges::transform(
            source.landmarks, hand.landmarks.begin(), [](const UFeelPoint3& point) -> HandPoint {
                return {.x = point.x, .y = point.y, .z = point.z};
            }
        );
        std::ranges::transform(
            source.worldLandmarks,
            hand.worldLandmarks.begin(),
            [](const UFeelPoint3& point) -> HandPoint {
                return {.x = point.x, .y = point.y, .z = point.z};
            }
        );
        std::ranges::copy(source.fingerCurl, hand.fingerCurl.begin());
        result.hands.push_back(hand);
    }
    return result;
}

auto Processor::bodyTracking() -> BodyTrackingResult
{
    constexpr std::string_view operation = "retrieve the body";

    UFeelBodyTrackingResult native{};
    const Status status = checkStatus(ufeel_get_body_tracking_result(handle(), &native), operation);
    if (status == Status::UnsupportedFeature)
    {
        return {.status = BodyTrackingStatus::UnsupportedFeature, .body = {}};
    }
    throwUnless(status, operation, Status::NoBodyTracking);

    BodyTrackingResult result{
        .status = toKnown<BodyTrackingStatus>(native.status, operation, "body-tracking status"),
        .body = {},
    };
    if (!result.isValid())
    {
        return result;
    }

    const auto point = [](const UFeelBodyPoint& source) -> BodyPoint {
        return {.x = source.x, .y = source.y, .z = source.z, .visibility = source.visibility};
    };
    const auto arm = [](const UFeelBodyArm& source) -> BodyArm {
        return {.angle = source.angle, .bend = source.bend, .visibility = source.visibility};
    };
    const auto& source = native.body;
    result.body = {
        .presence = source.presence,
        .box =
            {.x = source.box.x,
             .y = source.box.y,
             .width = source.box.width,
             .height = source.box.height},
        .positionX = source.positionX,
        .positionY = source.positionY,
        .lean = source.lean,
        .leftArm = arm(source.leftArm),
        .rightArm = arm(source.rightArm),
        .feedback = static_cast<BodyFeedback>(source.feedback & 0x3F),
        .trackedSeconds = source.trackedSeconds,
    };
    std::ranges::transform(source.landmarks, result.body.landmarks.begin(), point);
    std::ranges::transform(source.worldLandmarks, result.body.worldLandmarks.begin(), point);
    return result;
}

auto Processor::faceRecognition() -> FaceRecognitionResult
{
    constexpr std::string_view operation = "retrieve the recognized person";

    UFeelFaceRecognitionResult native{};
    const Status status =
        checkStatus(ufeel_get_face_recognition_result(handle(), &native), operation);
    if (status == Status::UnsupportedFeature)
    {
        return {.status = FaceRecognitionStatus::UnsupportedFeature};
    }
    throwUnless(status, operation, Status::NoFaceRecognition);

    return {
        .status =
            toKnown<FaceRecognitionStatus>(native.status, operation, "face-recognition status"),
        .personId = native.personId,
        .similarity = native.similarity,
        .rememberProgress = native.rememberProgress,
        .face =
            {.x = native.face.x,
             .y = native.face.y,
             .width = native.face.width,
             .height = native.face.height},
    };
}

void Processor::beginRememberingFace()
{
    require(ufeel_begin_remembering_face(handle()), "begin remembering a face");
}

void Processor::cancelRememberingFace()
{
    require(ufeel_cancel_remembering_face(handle()), "cancel remembering a face");
}

auto Processor::people() -> std::vector<std::uint32_t>
{
    constexpr std::string_view operation = "list the remembered people";

    std::int32_t count = 0;
    const Status status = checkStatus(ufeel_get_people(handle(), nullptr, 0, &count), operation);
    if (status == Status::UnsupportedFeature)
    {
        return {};
    }
    throwUnless(status, operation);

    std::vector<std::uint32_t> ids(static_cast<std::size_t>(count));
    require(ufeel_get_people(handle(), ids.data(), count, &count), operation);
    return ids;
}

auto Processor::forgetPerson(
    std::uint32_t personId
) -> bool
{
    return trueUnless(
        ufeel_forget_person(handle(), personId), "forget a person", Status::InvalidArgument
    );
}

void Processor::forgetEveryone()
{
    require(ufeel_forget_everyone(handle()), "forget everyone");
}

auto Processor::savePeople(
    const std::filesystem::path& path
) -> bool
{
    requirePath(path, "people path");
    return trueUnless(
        ufeel_save_people(handle(), toUtf8(path).c_str()),
        "save the remembered people",
        Status::PeopleFileFailed
    );
}

auto Processor::loadPeople(
    const std::filesystem::path& path
) -> bool
{
    requirePath(path, "people path");
    return trueUnless(
        ufeel_load_people(handle(), toUtf8(path).c_str()),
        "load the remembered people",
        Status::PeopleFileFailed
    );
}

void Processor::setHandTrackingMaxHands(
    int count
)
{
    require(
        ufeel_set_hand_tracking_max_hands(handle(), count), "change the number of tracked hands"
    );
}

void Processor::setHandTrackingPointerArea(
    const FaceBox& area
)
{
    require(
        ufeel_set_hand_tracking_pointer_area(
            handle(), {.x = area.x, .y = area.y, .width = area.width, .height = area.height}
        ),
        "change the hand pointer area"
    );
}

void Processor::setSpeechToTextEnabled(
    bool enabled
)
{
    require(
        ufeel_set_speech_to_text_enabled(handle(), enabled ? 1 : 0),
        "change the speech-to-text state"
    );
}

auto Processor::setSpeechVocabulary(
    const std::vector<std::string>& phrases
) -> bool
{
    constexpr std::string_view operation = "set the speech vocabulary";

    std::vector<const char*> pointers;
    pointers.reserve(phrases.size());
    for (const auto& phrase : phrases)
    {
        pointers.push_back(phrase.c_str());
    }
    if (pointers.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
    {
        throw std::invalid_argument("Too many speech phrases.");
    }

    const Status status = checkStatus(
        ufeel_set_speech_vocabulary(
            handle(), pointers.data(), static_cast<std::int32_t>(pointers.size())
        ),
        operation
    );
    if (status == Status::InvalidArgument)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

auto Processor::setSpeechModel(
    const std::filesystem::path& modelPath
) -> bool
{
    constexpr std::string_view operation = "set the speech model";

    requirePath(modelPath, "speech model path");
    const Status status =
        checkStatus(ufeel_set_speech_model(handle(), toUtf8(modelPath).c_str()), operation);
    if (status == Status::InvalidArgument)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

void Processor::setHeartRatePairingCode(
    const std::string& code
)
{
    require(
        ufeel_set_heart_rate_pairing_code(handle(), code.c_str()), "set the heart-rate pairing code"
    );
}

void Processor::setSpeechClearDelay(
    std::chrono::milliseconds delay
)
{
    if (delay.count() < 0 || delay.count() > std::numeric_limits<std::int32_t>::max())
    {
        throw std::invalid_argument(
            "The speech clear delay must fit in 0..INT32_MAX milliseconds."
        );
    }
    require(
        ufeel_set_speech_clear_delay(handle(), static_cast<std::int32_t>(delay.count())),
        "set the speech clear delay"
    );
}

void Processor::setEyeTrackingHeadWeight(
    float weight
)
{
    require(
        ufeel_set_eye_tracking_head_weight(handle(), weight), "set the eye-tracking head weight"
    );
}

auto Processor::correctEyeTrackingDrift(
    float screenX, float screenY
) -> bool
{
    constexpr std::string_view operation = "correct the eye-tracking drift";

    const Status status =
        checkStatus(ufeel_correct_eye_tracking_drift(handle(), screenX, screenY), operation);
    if (status == Status::InvalidState)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

void Processor::resetEyeTrackingDriftCorrection()
{
    require(
        ufeel_reset_eye_tracking_drift_correction(handle()),
        "reset the eye-tracking drift correction"
    );
}

auto Processor::cameras() -> std::vector<Camera>
{
    constexpr std::string_view operation = "list the cameras";

    const auto result =
        createNativeResult<ufeel_create_cameras_result, ufeel_free_cameras_result>();
    require(ufeel_get_cameras_result(handle(), result.get()), operation);

    std::vector<Camera> cameras;
    for (const UFeelCamera& camera : items(result->cameras, result->count, operation))
    {
        if (camera.id == nullptr || camera.name == nullptr)
        {
            throw malformed(operation, "null camera id or name");
        }
        cameras.push_back({
            .id = camera.id,
            .name = camera.name,
            .isInfrared = camera.isInfrared != 0,
            .isDefault = camera.isDefault != 0,
        });
    }
    return cameras;
}

auto Processor::selectCamera(
    const CameraSelection& selection
) -> bool
{
    return trueUnless(
        ufeel_select_camera(
            handle(),
            selection.id.c_str(),
            selection.width,
            selection.height,
            static_cast<std::int32_t>(selection.format)
        ),
        "select the camera",
        Status::InvalidArgument
    );
}

auto Processor::microphones() -> std::vector<Microphone>
{
    constexpr std::string_view operation = "list the microphones";

    const auto result =
        createNativeResult<ufeel_create_microphones_result, ufeel_free_microphones_result>();
    const Status status =
        checkStatus(ufeel_get_microphones_result(handle(), result.get()), operation);
    if (status == Status::UnsupportedFeature)
    {
        return {};
    }
    throwUnless(status, operation);

    std::vector<Microphone> microphones;
    for (const UFeelMicrophone& microphone : items(result->microphones, result->count, operation))
    {
        if (microphone.id == nullptr || microphone.name == nullptr)
        {
            throw malformed(operation, "null microphone id or name");
        }
        microphones.push_back({
            .id = microphone.id,
            .name = microphone.name,
            .isDefault = microphone.isDefault != 0,
        });
    }
    return microphones;
}

auto Processor::selectMicrophone(
    const std::string& id
) -> bool
{
    constexpr std::string_view operation = "select the microphone";

    const Status status =
        checkStatus(ufeel_set_microphone(handle(), id.empty() ? nullptr : id.c_str()), operation);
    if (status == Status::InvalidArgument)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

auto Processor::haveMicrophonesChanged() -> bool
{
    constexpr std::string_view operation = "check the microphones";

    std::int32_t changed = 0;
    const Status status = checkStatus(ufeel_get_microphones_changed(handle(), &changed), operation);
    if (status == Status::UnsupportedFeature)
    {
        return false;
    }
    throwUnless(status, operation);
    return changed != 0;
}

void Processor::beginEyeTrackingCalibration()
{
    require(ufeel_begin_eye_tracking_calibration(handle()), "begin eye-tracking calibration");
}

void Processor::setEyeTrackingCalibrationTarget(
    float screenX, float screenY
)
{
    require(
        ufeel_set_eye_tracking_calibration_target(handle(), screenX, screenY),
        "set the eye-tracking calibration target"
    );
}

auto Processor::finishEyeTrackingCalibration() -> bool
{
    constexpr std::string_view operation = "finish eye-tracking calibration";

    const Status status = checkStatus(ufeel_finish_eye_tracking_calibration(handle()), operation);
    if (status == Status::EyeTrackingCalibrationFailed)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

void Processor::cancelEyeTrackingCalibration()
{
    require(ufeel_cancel_eye_tracking_calibration(handle()), "cancel eye-tracking calibration");
}

void Processor::clearEyeTrackingCalibration()
{
    require(ufeel_clear_eye_tracking_calibration(handle()), "clear eye-tracking calibration");
}

auto Processor::eyeTrackingCalibrationProgress() -> EyeTrackingCalibrationProgress
{
    UFeelEyeTrackingCalibrationProgress native{};
    require(
        ufeel_get_eye_tracking_calibration_progress(handle(), &native),
        "retrieve eye-tracking calibration progress"
    );

    return {
        .targetsWithEnoughSamples = native.targetsWithEnoughSamples,
        .targetCount = native.targetCount,
        .samplesForCurrentTarget = native.samplesForCurrentTarget,
        .requiredSamplesPerTarget = native.requiredSamplesPerTarget,
    };
}

auto Processor::eyeTrackingCalibrationDiagnostics() -> EyeTrackingCalibrationDiagnostics
{
    constexpr std::string_view operation = "retrieve eye-tracking calibration diagnostics";

    UFeelEyeTrackingCalibrationDiagnostics native{};
    require(ufeel_get_eye_tracking_calibration_diagnostics(handle(), &native), operation);

    return {
        .failureReason = toKnown<EyeTrackingCalibrationFailureReason>(
            native.failureReason, operation, "failure reason"
        ),
        .inputTargetCount = native.inputTargetCount,
        .targetsWithEnoughRawSamples = native.targetsWithEnoughRawSamples,
        .targetsWithEnoughRetainedSamples = native.targetsWithEnoughRetainedSamples,
        .validTargetCount = native.validTargetCount,
        .minimumRetainedSamples = native.minimumRetainedSamples,
        .maximumRetainedSamples = native.maximumRetainedSamples,
        .horizontalSpan = native.horizontalSpan,
        .verticalSpan = native.verticalSpan,
        .meanCrossValidationError = native.meanCrossValidationError,
        .maximumCrossValidationError = native.maximumCrossValidationError,
        .crossValidationTargetsEvaluated = native.crossValidationTargetsEvaluated,
        .meanErrorExceeded = native.meanErrorExceeded != 0,
        .maximumErrorExceeded = native.maximumErrorExceeded != 0,
        .regressionFailures = native.regressionFailures,
        .invalidTargetCount = native.invalidTargetCount,
        .targetsWithInsufficientRawSamples = native.targetsWithInsufficientRawSamples,
        .targetsWithInsufficientRetainedSamples = native.targetsWithInsufficientRetainedSamples,
    };
}

auto Processor::saveEyeTrackingCalibrationProfile(
    const std::filesystem::path& path
) -> bool
{
    constexpr std::string_view operation = "save the eye-tracking calibration profile";

    requirePath(path, "profile path");
    const Status status = checkStatus(
        ufeel_save_eye_tracking_calibration_profile(handle(), toUtf8(path).c_str()), operation
    );
    if (status == Status::EyeTrackingProfileFailed)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

auto Processor::beginEmotionCalibration() -> bool
{
    return trueUnless(
        ufeel_begin_emotion_calibration(handle()),
        "begin emotion calibration",
        Status::EmotionCalibrationFailed
    );
}

void Processor::setEmotionCalibrationTarget(
    Emotion emotion
)
{
    require(
        ufeel_set_emotion_calibration_target(handle(), std::string(toString(emotion)).c_str()),
        "set the emotion calibration target"
    );
}

auto Processor::finishEmotionCalibration() -> bool
{
    return trueUnless(
        ufeel_finish_emotion_calibration(handle()),
        "finish emotion calibration",
        Status::EmotionCalibrationFailed
    );
}

void Processor::cancelEmotionCalibration()
{
    require(ufeel_cancel_emotion_calibration(handle()), "cancel emotion calibration");
}

void Processor::clearEmotionCalibration()
{
    require(ufeel_clear_emotion_calibration(handle()), "clear emotion calibration");
}

auto Processor::emotionCalibrationProgress() -> EmotionCalibrationProgress
{
    UFeelEmotionCalibrationProgress native{};
    require(
        ufeel_get_emotion_calibration_progress(handle(), &native),
        "retrieve emotion calibration progress"
    );

    return {
        .targetsWithEnoughSamples = native.targetsWithEnoughSamples,
        .targetCount = native.targetCount,
        .samplesForCurrentTarget = native.samplesForCurrentTarget,
        .requiredSamplesPerTarget = native.requiredSamplesPerTarget,
    };
}

auto Processor::emotionCalibrationDiagnostics() -> EmotionCalibrationDiagnostics
{
    constexpr std::string_view operation = "retrieve emotion calibration diagnostics";

    UFeelEmotionCalibrationDiagnostics native{};
    require(ufeel_get_emotion_calibration_diagnostics(handle(), &native), operation);

    return {
        .failureReason = toKnown<EmotionCalibrationFailureReason>(
            native.failureReason, operation, "failure reason"
        ),
        .targetCount = native.targetCount,
        .targetsWithEnoughSamples = native.targetsWithEnoughSamples,
        .minimumSamples = native.minimumSamples,
        .maximumSamples = native.maximumSamples,
        .meanAccuracy = native.meanAccuracy,
        .weakestTarget =
            native.weakestTarget >= 0 ? std::optional<int>(native.weakestTarget) : std::nullopt,
        .weakestTargetAccuracy = native.weakestTargetAccuracy,
    };
}

auto Processor::saveEmotionCalibrationProfile(
    const std::filesystem::path& path
) -> bool
{
    requirePath(path, "profile path");
    return trueUnless(
        ufeel_save_emotion_calibration_profile(handle(), toUtf8(path).c_str()),
        "save the emotion calibration profile",
        Status::EmotionProfileFailed
    );
}

auto Processor::loadEmotionCalibrationProfile(
    const std::filesystem::path& path
) -> bool
{
    requirePath(path, "profile path");
    return trueUnless(
        ufeel_load_emotion_calibration_profile(handle(), toUtf8(path).c_str()),
        "load the emotion calibration profile",
        Status::EmotionProfileFailed
    );
}

auto Processor::loadEyeTrackingCalibrationProfile(
    const std::filesystem::path& path
) -> bool
{
    constexpr std::string_view operation = "load the eye-tracking calibration profile";

    requirePath(path, "profile path");
    const Status status = checkStatus(
        ufeel_load_eye_tracking_calibration_profile(handle(), toUtf8(path).c_str()), operation
    );
    if (status == Status::EyeTrackingProfileFailed)
    {
        return false;
    }
    throwUnless(status, operation);
    return true;
}

} // namespace ufeel
