#include "DataProcessor.hpp"

#if UFEEL_ENABLE_BODY_TRACKING
#include "BodyTracking/BodyTrackingDetector.hpp"
#endif
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionDetector.hpp"
#include "Emotions/EmotionResult.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechToTextDetector.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/CameraList.hpp"
#include "Utils/CameraReader.hpp"
#include "Utils/FrameSource.hpp"
#include "Utils/Utf8Path.hpp"
#if UFEEL_ENABLE_EMOTIONS || UFEEL_ENABLE_EYE_TRACKING || UFEEL_ENABLE_HAND_TRACKING ||            \
    UFEEL_ENABLE_BODY_TRACKING || UFEEL_ENABLE_FACE_RECOGNITION
#include "Utils/VideoFileReader.hpp"
#endif
#if UFEEL_ENABLE_EYE_TRACKING
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#endif
#if UFEEL_ENABLE_HAND_TRACKING
#include "HandTracking/HandTrackingDetector.hpp"
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
#include "FaceRecognition/FaceRecognitionDetector.hpp"
#endif
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#if UFEEL_ENABLE_HEART_RATE
#include "HeartRate/HeartRateDetector.hpp"
#include "HeartRate/HeartRateSource.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <opencv2/core/mat.hpp>
#include <opencv2/core/types.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr auto kFollowedFaceLife = std::chrono::seconds(2);

constexpr auto kValidDetectionMask =
    static_cast<std::uint32_t>(Emotions) | static_cast<std::uint32_t>(EyeTracking) |
    static_cast<std::uint32_t>(Speech) | static_cast<std::uint32_t>(HeartRate) |
    static_cast<std::uint32_t>(HandTracking) | static_cast<std::uint32_t>(BodyTracking) |
    static_cast<std::uint32_t>(FaceRecognition);

constexpr auto kSupportedDetectionMask = 0U
#if UFEEL_ENABLE_EMOTIONS
                                         | static_cast<std::uint32_t>(Emotions)
#endif
#if UFEEL_ENABLE_EYE_TRACKING
                                         | static_cast<std::uint32_t>(EyeTracking)
#endif
#if UFEEL_ENABLE_SPEECH_TO_TEXT
                                         | static_cast<std::uint32_t>(Speech)
#endif
#if UFEEL_ENABLE_HEART_RATE
                                         | static_cast<std::uint32_t>(HeartRate)
#endif
#if UFEEL_ENABLE_HAND_TRACKING
                                         | static_cast<std::uint32_t>(HandTracking)
#endif
#if UFEEL_ENABLE_BODY_TRACKING
                                         | static_cast<std::uint32_t>(BodyTracking)
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
                                         | static_cast<std::uint32_t>(FaceRecognition)
#endif
    ;

constexpr auto kVideoDetectionMask = 0U
#if UFEEL_ENABLE_EMOTIONS
                                     | static_cast<std::uint32_t>(Emotions)
#endif
#if UFEEL_ENABLE_EYE_TRACKING
                                     | static_cast<std::uint32_t>(EyeTracking)
#endif
#if UFEEL_ENABLE_HAND_TRACKING
                                     | static_cast<std::uint32_t>(HandTracking)
#endif
#if UFEEL_ENABLE_BODY_TRACKING
                                     | static_cast<std::uint32_t>(BodyTracking)
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
                                     | static_cast<std::uint32_t>(FaceRecognition)
#endif
    ;

constexpr auto needsVideoFrame(
    std::uint32_t detectionType
) noexcept -> bool
{
    return (detectionType & kVideoDetectionMask) != 0U;
}

auto requireFrameReader(
    std::function<bool(cv::Mat&)> frameReader
) -> std::function<bool(cv::Mat&)>
{
    if (!frameReader)
    {
        throw std::invalid_argument("A frame reader is required.");
    }

    return frameReader;
}

auto toFrameRead(
    bool read
) -> FrameRead
{
    return read ? FrameRead::Frame : FrameRead::NoFrame;
}

} // namespace

DataProcessor::DataProcessor(
    const std::string& modelDirectory, const std::string& speechModelPath
)
    : DataProcessor(modelDirectory, speechModelPath, DataProcessorDevices{})
{
}

DataProcessor::DataProcessor(
    const std::string& modelDirectory, const std::string& speechModelPath, int cameraIndex
)
    : DataProcessor(
          modelDirectory,
          speechModelPath,
          DataProcessorDevices{.frameSource = FrameSource{.cameraIndex = cameraIndex}}
      )
{
}

DataProcessor::DataProcessor(
    const std::string& modelDirectory,
    const std::string& speechModelPath,
    std::function<bool(cv::Mat&)> frameReader
)
    : DataProcessor(
          modelDirectory,
          speechModelPath,
          DataProcessorDevices{.frameReader = requireFrameReader(std::move(frameReader))}
      )
{
}

DataProcessor::DataProcessor(
    const std::string& modelDirectory,
    const std::string& speechModelPath,
    DataProcessorDevices devices
)
    : cameraLister_(
          devices.cameraLister ? std::move(devices.cameraLister)
                               : [] -> std::vector<CameraInfo> { return listCameras(); }
      )
    , supportedDetections_(kSupportedDetectionMask)
{
#if UFEEL_ENABLE_EMOTIONS
    emotionDetector_ = std::make_unique<EmotionDetector>(pathFromUtf8(modelDirectory));
#endif
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_ = std::make_unique<EyeTrackingDetector>(modelDirectory);
#endif
#if UFEEL_ENABLE_HAND_TRACKING
    handTrackingDetector_ = std::make_unique<HandTrackingDetector>(modelDirectory);
#endif
#if UFEEL_ENABLE_BODY_TRACKING
    bodyTrackingDetector_ = std::make_unique<BodyTrackingDetector>(modelDirectory);
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
    faceRecognitionDetector_ = std::make_unique<FaceRecognitionDetector>(modelDirectory);
#endif
#if UFEEL_ENABLE_SPEECH_TO_TEXT
    if (!speechModelPath.empty())
    {
        speechToTextDetector_ = devices.audioSource
                                    ? std::make_unique<SpeechToTextDetector>(
                                          speechModelPath, std::move(devices.audioSource)
                                      )
                                    : std::make_unique<SpeechToTextDetector>(speechModelPath);
    }
    else
    {
        supportedDetections_ &= ~static_cast<std::uint32_t>(Speech);
    }
#else
    static_cast<void>(speechModelPath);
#endif
#if UFEEL_ENABLE_HEART_RATE
    heartRateSources_ = std::move(devices.heartRateSources);
#endif

    if (devices.frameReader)
    {
        grabFrame_ = [this, reader = std::move(devices.frameReader)] -> FrameRead {
            return toFrameRead(reader(frame_) && !frame_.empty());
        };
        return;
    }

    const auto& source = devices.frameSource;
    switch (source.kind)
    {
    case FrameSourceKind::Camera:
        cameraIndex_ = source.cameraIndex;
        camera_ = std::make_unique<CameraReader>(
            CameraSettings{.index = source.cameraIndex}, std::move(devices.camera)
        );
        grabFrame_ = [this] -> FrameRead { return camera_->grab(); };
        decodeFrame_ = [this](cv::Mat& frame) -> bool { return camera_->retrieve(frame); };
        break;
    case FrameSourceKind::VideoFile: {
#if UFEEL_ENABLE_EMOTIONS || UFEEL_ENABLE_EYE_TRACKING || UFEEL_ENABLE_HAND_TRACKING ||            \
    UFEEL_ENABLE_BODY_TRACKING || UFEEL_ENABLE_FACE_RECOGNITION
        auto reader = std::make_shared<VideoFileReader>(source.videoPath, source.loop);
        grabFrame_ = [reader] -> FrameRead { return toFrameRead(reader->grab()); };
        decodeFrame_ = [reader](cv::Mat& frame) -> bool { return reader->retrieve(frame); };
        break;
#else
        throw std::invalid_argument(
            "Video file sources need a camera feature, which this build does not include"
        );
#endif
    }
    case FrameSourceKind::External:
        externalFrames_ = true;
        grabFrame_ = [] -> FrameRead { return FrameRead::NoFrame; };
        break;
    }
}

auto DataProcessor::cameras() const -> std::vector<CameraInfo>
{
    auto cameras = cameraLister_();
    if (camera_)
    {
        const std::string defaultPath = cameraIndexPath(cameraIndex_);
        for (auto& camera : cameras)
        {
            camera.isDefault = camera.path == defaultPath;
        }
    }
    return cameras;
}

auto DataProcessor::selectCamera(
    const std::string& id, int width, int height, CameraFormat format
) -> DataProcessorStatus
{
    if (!camera_)
    {
        return DataProcessorStatus::InvalidState;
    }
    if (width < 0 || height < 0)
    {
        return DataProcessorStatus::InvalidArgument;
    }

    CameraSettings settings{
        .index = cameraIndex_, .width = width, .height = height, .format = format};
    if (!id.empty())
    {
        const auto cameras = cameraLister_();
        const auto camera = std::ranges::find_if(cameras, [&id](const CameraInfo& info) -> bool {
            return info.id == id || info.path == id;
        });
        if (camera == cameras.end())
        {
            return DataProcessorStatus::InvalidArgument;
        }
        settings.path = camera->path;
    }

    camera_->select(std::move(settings));
    releaseFrame();
    return DataProcessorStatus::Ok;
}

auto DataProcessor::updateFrame() -> DataProcessorStatus
{
    stopFollowingLostFace();
    if (externalFrames_)
    {
        return DataProcessorStatus::FrameUnavailable;
    }

    releaseFrame();
    const auto read = grabFrame_();
    if (read != FrameRead::Frame)
    {
        releaseFrame();
        return read == FrameRead::CameraUnavailable ? DataProcessorStatus::CameraUnavailable
                                                    : DataProcessorStatus::FrameUnavailable;
    }

    isFrameEncoded_ = static_cast<bool>(decodeFrame_);
    return DataProcessorStatus::Ok;
}

auto DataProcessor::captureFrame() -> DataProcessorStatus
{
    const auto status = updateFrame();
    return status == DataProcessorStatus::Ok && currentFrame().empty()
               ? DataProcessorStatus::FrameUnavailable
               : status;
}

auto DataProcessor::currentFrame() const -> const cv::Mat&
{
    if (isFrameEncoded_)
    {
        isFrameEncoded_ = false;
        if (!decodeFrame_(frame_))
        {
            frame_.release();
        }
    }
    return frame_;
}

void DataProcessor::releaseFrame()
{
    frame_.release();
    isFrameEncoded_ = false;
}

auto DataProcessor::setFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
    stopFollowingLostFace();
    if (frame.empty())
    {
        return DataProcessorStatus::InvalidFrame;
    }

    cv::Mat ownedFrame = frame.clone();
    if (ownedFrame.empty())
    {
        return DataProcessorStatus::InvalidFrame;
    }

    frame_ = std::move(ownedFrame);
    isFrameEncoded_ = false;
    return DataProcessorStatus::Ok;
}

auto DataProcessor::isBuiltIn(
    uint32_t detectionType
) -> bool
{
    return (detectionType & ~kSupportedDetectionMask) == 0;
}

auto DataProcessor::isSupported(
    uint32_t detectionType
) const -> bool
{
    return (detectionType & ~supportedDetections_) == 0;
}

auto DataProcessor::supportedDetections() const -> uint32_t
{
    return supportedDetections_;
}

auto DataProcessor::getFrame() const -> cv::Mat
{
    return currentFrame();
}

auto DataProcessor::validateDetectionType(
    uint32_t detectionType
) const -> DataProcessorStatus
{
    if ((detectionType & ~kValidDetectionMask) != 0)
    {
        return DataProcessorStatus::InvalidDetectionType;
    }
    if (!isSupported(detectionType))
    {
        return DataProcessorStatus::UnsupportedFeature;
    }
    return DataProcessorStatus::Ok;
}

void DataProcessor::markFrameUnavailable(
    [[maybe_unused]] uint32_t detectionType
)
{
#if UFEEL_ENABLE_EMOTIONS
    if (hasDetection(detectionType, Emotions))
    {
        emotions_ = {.status = EmotionStatus::FrameUnavailable};
    }
#endif
#if UFEEL_ENABLE_EYE_TRACKING
    if (hasDetection(detectionType, EyeTracking))
    {
        eyeTracking_ = {.status = EyeTrackingStatus::FrameUnavailable};
    }
#endif
#if UFEEL_ENABLE_HAND_TRACKING
    if (hasDetection(detectionType, HandTracking))
    {
        handTracking_ = {.status = HandTrackingStatus::FrameUnavailable};
    }
#endif
#if UFEEL_ENABLE_BODY_TRACKING
    if (hasDetection(detectionType, BodyTracking))
    {
        bodyTracking_ = {.status = BodyTrackingStatus::FrameUnavailable};
    }
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
    if (hasDetection(detectionType, FaceRecognition))
    {
        faceRecognition_ = {.status = FaceRecognitionStatus::FrameUnavailable};
    }
#endif
}

void DataProcessor::processCurrentFrame(
    uint32_t detectionType
)
{
    stopFollowingLostFace();
#if UFEEL_ENABLE_FACE_RECOGNITION
    if (hasDetection(detectionType, FaceRecognition))
    {
        recognizeFace();
    }
#endif
#if UFEEL_ENABLE_EMOTIONS
    if (hasDetection(detectionType, Emotions))
    {
        emotions_ = emotionDetector_->process(frame_);
    }
#endif
#if UFEEL_ENABLE_EYE_TRACKING
    if (hasDetection(detectionType, EyeTracking))
    {
        eyeTracking_ = eyeTrackingDetector_->process(frame_);
    }
#endif
#if UFEEL_ENABLE_HAND_TRACKING
    if (hasDetection(detectionType, HandTracking))
    {
        handTracking_ = handTrackingDetector_->process(frame_);
    }
#endif
#if UFEEL_ENABLE_BODY_TRACKING
    if (hasDetection(detectionType, BodyTracking))
    {
        bodyTracking_ = bodyTrackingDetector_->process(frame_);
    }
#endif
    if (hasDetection(detectionType, Speech))
    {
        updateSpeechToText();
    }
    if (hasDetection(detectionType, HeartRate))
    {
        updateHeartRate();
    }
}

auto DataProcessor::updateFromFrame(
    uint32_t detectionType, const cv::Mat& image
) -> DataProcessorStatus
{
    if (const auto status = validateDetectionType(detectionType); status != DataProcessorStatus::Ok)
    {
        return status;
    }

    if (needsVideoFrame(detectionType))
    {
        const auto frameStatus = setFrame(image);
        if (frameStatus != DataProcessorStatus::Ok)
        {
            markFrameUnavailable(detectionType);
            return frameStatus;
        }
    }

    processCurrentFrame(detectionType);
    return DataProcessorStatus::Ok;
}

auto DataProcessor::updateFromCurrentFrame(
    uint32_t detectionType
) -> DataProcessorStatus
{
    if (const auto status = validateDetectionType(detectionType); status != DataProcessorStatus::Ok)
    {
        return status;
    }

    if (needsVideoFrame(detectionType) && currentFrame().empty())
    {
        markFrameUnavailable(detectionType);
        return DataProcessorStatus::FrameUnavailable;
    }

    processCurrentFrame(detectionType);
    return DataProcessorStatus::Ok;
}

auto DataProcessor::update(
    uint32_t detectionType
) -> DataProcessorStatus
{
    if (const auto status = validateDetectionType(detectionType); status != DataProcessorStatus::Ok)
    {
        return status;
    }

    if (needsVideoFrame(detectionType))
    {
        const auto frameStatus = captureFrame();
        if (frameStatus != DataProcessorStatus::Ok)
        {
            markFrameUnavailable(detectionType);
            return frameStatus;
        }
    }

    processCurrentFrame(detectionType);
    return DataProcessorStatus::Ok;
}

auto DataProcessor::updateEmotions() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_EMOTIONS
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = captureFrame();
    if (frameStatus != DataProcessorStatus::Ok)
    {
        emotions_ = {.status = EmotionStatus::FrameUnavailable};
        return frameStatus;
    }

    emotions_ = emotionDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::updateEmotionsFromFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_EMOTIONS
    static_cast<void>(frame);
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = setFrame(frame);
    if (frameStatus != DataProcessorStatus::Ok)
    {
        emotions_ = {.status = EmotionStatus::FrameUnavailable};
        return frameStatus;
    }

    emotions_ = emotionDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getEmotions() const -> const EmotionResult&
{
    return emotions_;
}

auto DataProcessor::getEmotionsFromFrame(
    const cv::Mat& frame
) const -> EmotionResult
{
#if !UFEEL_ENABLE_EMOTIONS
    static_cast<void>(frame);
    return {.status = EmotionStatus::FrameUnavailable};
#else
    if (frame.empty())
    {
        return {.status = EmotionStatus::FrameUnavailable};
    }

    return emotionDetector_->preview(frame);
#endif
}

auto DataProcessor::updateEyeTracking() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_EYE_TRACKING
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = captureFrame();
    if (frameStatus != DataProcessorStatus::Ok)
    {
        eyeTracking_ = {.status = EyeTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    eyeTracking_ = eyeTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::updateEyeTrackingFromFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(frame);
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = setFrame(frame);
    if (frameStatus != DataProcessorStatus::Ok)
    {
        eyeTracking_ = {.status = EyeTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    eyeTracking_ = eyeTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getEyeTracking() const -> EyeTrackingResult
{
    return eyeTracking_;
}

auto DataProcessor::getEyeTrackingFromFrame(
    const cv::Mat& frame
) const -> EyeTrackingResult
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(frame);
    return {.status = EyeTrackingStatus::Disabled};
#else
    if (frame.empty())
    {
        return {.status = EyeTrackingStatus::FrameUnavailable};
    }

    return eyeTrackingDetector_->preview(frame);
#endif
}

auto DataProcessor::updateHandTracking() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HAND_TRACKING
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = captureFrame();
    if (frameStatus != DataProcessorStatus::Ok)
    {
        handTracking_ = {.status = HandTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    handTracking_ = handTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::updateHandTrackingFromFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HAND_TRACKING
    static_cast<void>(frame);
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = setFrame(frame);
    if (frameStatus != DataProcessorStatus::Ok)
    {
        handTracking_ = {.status = HandTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    handTracking_ = handTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getHandTracking() const -> const HandTrackingResult&
{
    return handTracking_;
}

auto DataProcessor::setHandTrackingMaxHands(
    int count
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HAND_TRACKING
    static_cast<void>(count);
    return DataProcessorStatus::UnsupportedFeature;
#else
    return handTrackingDetector_->setMaxHands(count) ? DataProcessorStatus::Ok
                                                     : DataProcessorStatus::InvalidArgument;
#endif
}

auto DataProcessor::setHandTrackingPointerArea(
    const HandPointerArea& area
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HAND_TRACKING
    static_cast<void>(area);
    return DataProcessorStatus::UnsupportedFeature;
#else
    return handTrackingDetector_->setPointerArea(area) ? DataProcessorStatus::Ok
                                                       : DataProcessorStatus::InvalidArgument;
#endif
}

auto DataProcessor::updateBodyTracking() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_BODY_TRACKING
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = captureFrame();
    if (frameStatus != DataProcessorStatus::Ok)
    {
        bodyTracking_ = {.status = BodyTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    bodyTracking_ = bodyTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::updateBodyTrackingFromFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_BODY_TRACKING
    static_cast<void>(frame);
    return DataProcessorStatus::UnsupportedFeature;
#else
    const auto frameStatus = setFrame(frame);
    if (frameStatus != DataProcessorStatus::Ok)
    {
        bodyTracking_ = {.status = BodyTrackingStatus::FrameUnavailable};
        return frameStatus;
    }

    bodyTracking_ = bodyTrackingDetector_->process(frame_);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getBodyTracking() const -> const BodyTrackingResult&
{
    return bodyTracking_;
}

auto DataProcessor::updateFaceRecognition() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_FACE_RECOGNITION
    return DataProcessorStatus::UnsupportedFeature;
#else
    return update(FaceRecognition);
#endif
}

auto DataProcessor::updateFaceRecognitionFromFrame(
    const cv::Mat& frame
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_FACE_RECOGNITION
    static_cast<void>(frame);
    return DataProcessorStatus::UnsupportedFeature;
#else
    return updateFromFrame(FaceRecognition, frame);
#endif
}

auto DataProcessor::getFaceRecognition() const -> const FaceRecognitionResult&
{
    return faceRecognition_;
}

void DataProcessor::recognizeFace()
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    faceRecognition_ = faceRecognitionDetector_->process(frame_);
    if (const auto& face = faceRecognitionDetector_->recognizedFace())
    {
        followFace(face);
        followedAt_ = std::chrono::steady_clock::now();
    }
#endif
}

void DataProcessor::stopFollowingLostFace()
{
    if (followedAt_ && std::chrono::steady_clock::now() - *followedAt_ > kFollowedFaceLife)
    {
        followFace(std::nullopt);
        followedAt_.reset();
    }
}

void DataProcessor::followFace(
    [[maybe_unused]] const std::optional<cv::Rect2f>& face
)
{
#if UFEEL_ENABLE_EMOTIONS
    emotionDetector_->follow(face);
#endif
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->follow(face);
#endif
#if UFEEL_ENABLE_BODY_TRACKING
    bodyTrackingDetector_->follow(face);
#endif
}

void DataProcessor::beginRememberingFace()
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    faceRecognitionDetector_->beginRemembering();
    faceRecognition_ = {.status = FaceRecognitionStatus::Remembering};
#endif
}

void DataProcessor::cancelRememberingFace()
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    faceRecognitionDetector_->cancelRemembering();
    faceRecognition_ = {};
#endif
}

auto DataProcessor::getPeople() const -> std::vector<std::uint32_t>
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    return faceRecognitionDetector_->people();
#else
    return {};
#endif
}

auto DataProcessor::forgetPerson(
    [[maybe_unused]] std::uint32_t personId
) -> bool
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    if (!faceRecognitionDetector_->forget(personId))
    {
        return false;
    }
    faceRecognition_ = {};
    followFace(std::nullopt);
    followedAt_.reset();
    return true;
#else
    return false;
#endif
}

void DataProcessor::forgetEveryone()
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    faceRecognitionDetector_->forgetEveryone();
    faceRecognition_ = {};
    followFace(std::nullopt);
    followedAt_.reset();
#endif
}

auto DataProcessor::savePeople(
    [[maybe_unused]] const std::string& path
) const -> bool
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    return faceRecognitionDetector_->savePeople(path);
#else
    return false;
#endif
}

auto DataProcessor::loadPeople(
    [[maybe_unused]] const std::string& path
) -> bool
{
#if UFEEL_ENABLE_FACE_RECOGNITION
    if (!faceRecognitionDetector_->loadPeople(path))
    {
        return false;
    }
    faceRecognition_ = {};
    followFace(std::nullopt);
    followedAt_.reset();
    return true;
#else
    return false;
#endif
}

auto DataProcessor::updateSpeechToText() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    speechToTextDetector_->recoverCapture();
    const auto text = speechToTextDetector_->process();
    SpeechToTextStatus status = SpeechToTextStatus::Valid;
    if (!speechToTextEnabled_)
    {
        status = SpeechToTextStatus::Disabled;
    }
    else if (text.empty())
    {
        status = SpeechToTextStatus::NoSpeech;
    }

    speechToText_ = {
        .status = status,
        .text = speechToTextEnabled_ ? text : std::string{},
    };
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getSpeechToText() const -> const SpeechToTextResult&
{
    return speechToText_;
}

auto DataProcessor::updateMicrophones() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    microphones_ = speechToTextDetector_->microphones();
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getMicrophones() const -> const std::vector<Microphone>&
{
    return microphones_;
}

auto DataProcessor::selectMicrophone(
    const std::string& id
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    static_cast<void>(id);
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    return speechToTextDetector_->selectMicrophone(id) ? DataProcessorStatus::Ok
                                                       : DataProcessorStatus::InvalidArgument;
#endif
}

auto DataProcessor::updateMicrophonesChanged() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    microphonesChanged_ = speechToTextDetector_->microphonesChanged();
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getMicrophonesChanged() const -> bool
{
    return microphonesChanged_;
}

void DataProcessor::beginEyeTrackingCalibration()
{
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->beginCalibration();
#endif
}

auto DataProcessor::setEyeTrackingCalibrationTarget(
    float x, float y
) -> bool
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(x);
    static_cast<void>(y);
    return false;
#else
    return eyeTrackingDetector_->setCalibrationTarget(x, y);
#endif
}

auto DataProcessor::finishEyeTrackingCalibration() -> bool
{
#if !UFEEL_ENABLE_EYE_TRACKING
    return false;
#else
    return eyeTrackingDetector_->finishCalibration();
#endif
}

void DataProcessor::cancelEyeTrackingCalibration()
{
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->cancelCalibration();
#endif
}

void DataProcessor::clearEyeTrackingCalibration()
{
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->clearCalibration();
#endif
}

void DataProcessor::setEyeTrackingHeadWeight(
    float weight
)
{
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->setHeadWeight(weight);
#else
    static_cast<void>(weight);
#endif
}

auto DataProcessor::correctEyeTrackingDrift(
    float x, float y
) -> bool
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(x);
    static_cast<void>(y);
    return false;
#else
    return eyeTrackingDetector_->correctDrift(x, y);
#endif
}

void DataProcessor::resetEyeTrackingDriftCorrection()
{
#if UFEEL_ENABLE_EYE_TRACKING
    eyeTrackingDetector_->resetDriftCorrection();
#endif
}

auto DataProcessor::getEyeTrackingCalibrationProgress() const -> EyeTrackingCalibrationProgress
{
#if !UFEEL_ENABLE_EYE_TRACKING
    return {};
#else
    return eyeTrackingDetector_->calibrationProgress();
#endif
}

auto DataProcessor::getEyeTrackingCalibrationDiagnostics() const
    -> EyeTrackingCalibrationDiagnostics
{
#if !UFEEL_ENABLE_EYE_TRACKING
    return {};
#else
    return eyeTrackingDetector_->calibrationDiagnostics();
#endif
}

auto DataProcessor::saveEyeTrackingCalibrationProfile(
    const std::string& path
) const -> bool
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(path);
    return false;
#else
    return eyeTrackingDetector_->saveCalibrationProfile(path);
#endif
}

auto DataProcessor::loadEyeTrackingCalibrationProfile(
    const std::string& path
) -> bool
{
#if !UFEEL_ENABLE_EYE_TRACKING
    static_cast<void>(path);
    return false;
#else
    return eyeTrackingDetector_->loadCalibrationProfile(path);
#endif
}

auto DataProcessor::beginEmotionCalibration() -> bool
{
#if !UFEEL_ENABLE_EMOTIONS
    return false;
#else
    return emotionDetector_->beginCalibration();
#endif
}

auto DataProcessor::setEmotionCalibrationTarget(
    const std::string& emotion
) -> bool
{
#if !UFEEL_ENABLE_EMOTIONS
    static_cast<void>(emotion);
    return false;
#else
    return emotionDetector_->setCalibrationTarget(emotion);
#endif
}

auto DataProcessor::finishEmotionCalibration() -> bool
{
#if !UFEEL_ENABLE_EMOTIONS
    return false;
#else
    return emotionDetector_->finishCalibration();
#endif
}

void DataProcessor::cancelEmotionCalibration()
{
#if UFEEL_ENABLE_EMOTIONS
    emotionDetector_->cancelCalibration();
#endif
}

void DataProcessor::clearEmotionCalibration()
{
#if UFEEL_ENABLE_EMOTIONS
    emotionDetector_->clearCalibration();
#endif
}

auto DataProcessor::getEmotionCalibrationProgress() const -> EmotionCalibrationProgress
{
#if !UFEEL_ENABLE_EMOTIONS
    return {};
#else
    return emotionDetector_->calibrationProgress();
#endif
}

auto DataProcessor::getEmotionCalibrationDiagnostics() const -> EmotionCalibrationDiagnostics
{
#if !UFEEL_ENABLE_EMOTIONS
    return {};
#else
    return emotionDetector_->calibrationDiagnostics();
#endif
}

auto DataProcessor::saveEmotionCalibrationProfile(
    const std::string& path
) const -> bool
{
#if !UFEEL_ENABLE_EMOTIONS
    static_cast<void>(path);
    return false;
#else
    return emotionDetector_->saveCalibrationProfile(path);
#endif
}

auto DataProcessor::loadEmotionCalibrationProfile(
    const std::string& path
) -> bool
{
#if !UFEEL_ENABLE_EMOTIONS
    static_cast<void>(path);
    return false;
#else
    return emotionDetector_->loadCalibrationProfile(path);
#endif
}

auto DataProcessor::updateHeartRate() -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HEART_RATE
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!heartRateSensorDetector_)
    {
        heartRateSensorDetector_ =
            heartRateSources_.empty()
                ? std::make_unique<HeartRateSensorDetector>()
                : std::make_unique<HeartRateSensorDetector>(std::move(heartRateSources_));
        heartRateSensorDetector_->setPairingCode(heartRatePairingCode_);
    }
    heartRate_ = heartRateSensorDetector_->process();
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::getHeartRate() const -> HeartRateResult
{
    return heartRate_;
}

auto DataProcessor::getHeartRateVariability() const -> std::optional<double>
{
#if !UFEEL_ENABLE_HEART_RATE
    return std::nullopt;
#else
    return heartRateSensorDetector_ ? heartRateSensorDetector_->variability() : std::nullopt;
#endif
}

auto DataProcessor::setHeartRatePairingCode(
    [[maybe_unused]] const std::string& code
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_HEART_RATE
    return DataProcessorStatus::UnsupportedFeature;
#else
    constexpr std::size_t kMaxPairingCodeLength = 16;
    if (code.size() > kMaxPairingCodeLength || code.contains(':'))
    {
        return DataProcessorStatus::InvalidArgument;
    }

    heartRatePairingCode_ = code;
    if (heartRateSensorDetector_)
    {
        heartRateSensorDetector_->setPairingCode(code);
    }
    return DataProcessorStatus::Ok;
#endif
}

void DataProcessor::toggleSpeechToText(
    bool state
)
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    static_cast<void>(state);
    speechToTextEnabled_ = false;
    speechToText_ = {.status = SpeechToTextStatus::Disabled};
#else
    speechToTextEnabled_ = state && speechToTextDetector_;
    if (!speechToTextEnabled_)
    {
        speechToText_ = {.status = SpeechToTextStatus::Disabled};
    }

    if (speechToTextDetector_)
    {
        speechToTextDetector_->toggle(state);
    }
#endif
}

DataProcessor::~DataProcessor() = default;

auto DataProcessor::setSpeechVocabulary(
    [[maybe_unused]] const std::vector<std::string>& phrases
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    return speechToTextDetector_->setVocabulary(phrases) ? DataProcessorStatus::Ok
                                                         : DataProcessorStatus::InvalidArgument;
#endif
}

auto DataProcessor::setSpeechModel(
    [[maybe_unused]] const std::string& modelPath
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }
    if (modelPath.empty())
    {
        return DataProcessorStatus::InvalidArgument;
    }

    return speechToTextDetector_->setModel(modelPath) ? DataProcessorStatus::Ok
                                                      : DataProcessorStatus::InvalidArgument;
#endif
}

auto DataProcessor::setSpeechEndpointer(
    [[maybe_unused]] const SpeechEndpointer& endpointer
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }
    if (endpointer.mode < 0 || endpointer.mode > 3 || !(endpointer.startMaxSeconds > 0.0F) ||
        !(endpointer.endSilenceSeconds > 0.0F) || !(endpointer.maxSeconds > 0.0F))
    {
        return DataProcessorStatus::InvalidArgument;
    }

    speechToTextDetector_->setEndpointer(endpointer);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::pollSpeechUtterance(
    std::optional<SpeechUtterance>& utterance
) -> DataProcessorStatus
{
    utterance.reset();
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    utterance = speechToTextDetector_->pollUtterance();
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::isSpeechWordKnown(
    [[maybe_unused]] const std::string& word, bool& known
) const -> DataProcessorStatus
{
    known = false;
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }

    known = speechToTextDetector_->knowsWord(word);
    return DataProcessorStatus::Ok;
#endif
}

auto DataProcessor::setSpeechClearDelay(
    std::chrono::milliseconds delay
) -> DataProcessorStatus
{
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    static_cast<void>(delay);
    return DataProcessorStatus::UnsupportedFeature;
#else
    if (!speechToTextDetector_)
    {
        return DataProcessorStatus::UnsupportedFeature;
    }
    if (delay < std::chrono::milliseconds::zero())
    {
        return DataProcessorStatus::InvalidArgument;
    }

    speechToTextDetector_->setTextLifetime(delay);
    return DataProcessorStatus::Ok;
#endif
}
