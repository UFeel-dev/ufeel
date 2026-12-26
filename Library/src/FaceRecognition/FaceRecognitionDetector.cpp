#include "FaceRecognition/FaceRecognitionDetector.hpp"

#include "Emotions/Inference/FaceDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "FaceRecognition/KnownPeople.hpp"
#include "Utils/FrameFormat.hpp"
#include "Utils/Utf8Path.hpp"
#include "opencv2/core/cvstd_wrapper.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/objdetect/face.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr float SAME_PERSON = 0.5F;
constexpr float STRANGER = 0.35F;
constexpr float MINIMUM_MARGIN = 0.1F;
constexpr float SMALLEST_FACE = 60.0F;
constexpr float SMALLEST_REMEMBERED_FACE = 80.0F;
constexpr float CLEARLY_CLOSER = 1.5F;
constexpr std::size_t MAXIMUM_FACES = 3;
constexpr std::size_t SAMPLES_TO_REMEMBER = 10;
constexpr int VOTES = 3;
constexpr auto SAMPLE_INTERVAL = std::chrono::milliseconds(150);
constexpr auto ABSENCE = std::chrono::milliseconds(1500);
constexpr std::uint32_t NOBODY = 0;

class SFaceModels final : public ufeel::internal::FaceModels
{
public:

    explicit SFaceModels(
        const std::string& modelDirectory
    )
        : detectorPath_(modelDirectory + "/Emotions/face_detection_yunet_2023mar.onnx")
        , recognizerPath_(
              modelDirectory + "/FaceRecognition/face_recognition_sface_2021dec_int8.onnx"
          )
    {
        for (auto const& path : {detectorPath_, recognizerPath_})
        {
            if (!std::filesystem::exists(pathFromUtf8(path)))
            {
                throw std::runtime_error("Missing face recognition model: " + path);
            }
        }
    }

    auto detect(
        const cv::Mat& frame
    ) -> std::vector<FaceDetection> override
    {
        if (!detector_)
        {
            detector_.emplace(narrowPath(pathFromUtf8(detectorPath_)));
        }
        return detector_->detectAll(frame);
    }

    auto embed(
        const cv::Mat& frame, const FaceDetection& face
    ) -> FaceEmbedding override
    {
        if (recognizer_.empty())
        {
            recognizer_ =
                cv::FaceRecognizerSF::create(narrowPath(pathFromUtf8(recognizerPath_)), "");
        }

        constexpr int landmarksColumn = 4;
        cv::Mat row = cv::Mat::zeros(1, 15, CV_32F);
        row.at<float>(0, 0) = face.box.x;
        row.at<float>(0, 1) = face.box.y;
        row.at<float>(0, 2) = face.box.width;
        row.at<float>(0, 3) = face.box.height;
        for (std::size_t index = 0; index < face.landmarks.size(); ++index)
        {
            int const column = landmarksColumn + (static_cast<int>(index) * 2);
            row.at<float>(0, column) = face.landmarks.at(index).x;
            row.at<float>(0, column + 1) = face.landmarks.at(index).y;
        }

        cv::Mat aligned;
        cv::Mat feature;
        recognizer_->alignCrop(frame, row, aligned);
        recognizer_->feature(aligned, feature);
        FaceEmbedding embedding{};
        if (feature.total() != embedding.size() || feature.type() != CV_32F)
        {
            throw std::runtime_error("Unexpected face recognition model output.");
        }
        std::copy_n(feature.ptr<float>(), embedding.size(), embedding.begin());
        return normalized(embedding);
    }

private:

    std::string detectorPath_;
    std::string recognizerPath_;
    std::optional<FaceDetector> detector_;
    cv::Ptr<cv::FaceRecognizerSF> recognizer_;
};

[[nodiscard]] auto normalizedBox(
    const FaceDetection& face, const cv::Size& frame
) -> cv::Rect2f
{
    cv::Rect2f const visible =
        face.box &
        cv::Rect2f(0.0F, 0.0F, static_cast<float>(frame.width), static_cast<float>(frame.height));
    return {
        visible.x / static_cast<float>(frame.width),
        visible.y / static_cast<float>(frame.height),
        visible.width / static_cast<float>(frame.width),
        visible.height / static_cast<float>(frame.height),
    };
}

[[nodiscard]] auto toResultBox(
    const cv::Rect2f& box
) -> FaceRecognitionBox
{
    return {.x = box.x, .y = box.y, .width = box.width, .height = box.height};
}

[[nodiscard]] auto meanOf(
    const std::vector<FaceEmbedding>& samples
) -> FaceEmbedding
{
    FaceEmbedding sum{};
    for (auto const& sample : samples)
    {
        std::ranges::transform(sum, sample, sum.begin(), std::plus{});
    }
    return normalized(sum);
}

[[nodiscard]] auto isSure(
    const PersonMatch& match
) -> bool
{
    return match.similarity >= SAME_PERSON && match.margin >= MINIMUM_MARGIN;
}

} // namespace

FaceRecognitionDetector::FaceRecognitionDetector(
    const std::string& modelDirectory
)
    : FaceRecognitionDetector(std::make_unique<SFaceModels>(modelDirectory))
{
}

FaceRecognitionDetector::FaceRecognitionDetector(
    std::unique_ptr<ufeel::internal::FaceModels> models
)
    : models_(std::move(models))
{
    if (!models_)
    {
        throw std::invalid_argument("Face recognition needs its models.");
    }
}

FaceRecognitionDetector::~FaceRecognitionDetector() = default;

auto FaceRecognitionDetector::process(
    const cv::Mat& frame, Clock::time_point now
) -> FaceRecognitionResult
{
    if (frame.empty())
    {
        recognizedFace_.reset();
        return {.status = FaceRecognitionStatus::FrameUnavailable};
    }
    if (frameChecker_.isFrameIdentical(frame))
    {
        return frameChecker_.getResult();
    }

    recognizedFace_.reset();
    auto const result = analyze(toBgr(frame), now);
    frameChecker_.setFrame(frame);
    frameChecker_.setResult(result);
    return result;
}

auto FaceRecognitionDetector::recognizedFace() const -> const std::optional<cv::Rect2f>&
{
    return recognizedFace_;
}

auto FaceRecognitionDetector::analyze(
    const cv::Mat& frame, Clock::time_point now
) -> FaceRecognitionResult
{
    auto faces = models_->detect(frame);
    if (!seenAt_ || now - *seenAt_ > ABSENCE)
    {
        restart();
    }
    if (faces.empty())
    {
        return {
            .status = remembering_ ? FaceRecognitionStatus::Remembering
                                   : FaceRecognitionStatus::FaceUnavailable,
            .rememberProgress =
                static_cast<float>(samples_.size()) / static_cast<float>(SAMPLES_TO_REMEMBER),
        };
    }

    seenAt_ = now;
    std::ranges::sort(faces, std::ranges::greater{}, [](const FaceDetection& face) -> float {
        return face.box.area();
    });
    faces.resize(std::min(faces.size(), MAXIMUM_FACES));
    return remembering_ ? remember(frame, faces, now) : recognize(frame, faces);
}

auto FaceRecognitionDetector::remember(
    const cv::Mat& frame, const std::vector<FaceDetection>& faces, Clock::time_point now
) -> FaceRecognitionResult
{
    auto const& face = faces.front();
    auto const box = normalizedBox(face, frame.size());
    bool const isAlone =
        faces.size() == 1 || face.box.area() >= faces.at(1).box.area() * CLEARLY_CLOSER;
    bool const isDue = !sampledAt_ || now - *sampledAt_ >= SAMPLE_INTERVAL;
    if (isAlone && isDue && face.box.width >= SMALLEST_REMEMBERED_FACE)
    {
        auto const embedding = models_->embed(frame, face);
        if (!samples_.empty() && cosineSimilarity(meanOf(samples_), embedding) < SAME_PERSON)
        {
            samples_.clear();
        }
        samples_.push_back(embedding);
        sampledAt_ = now;
    }

    if (samples_.size() < SAMPLES_TO_REMEMBER)
    {
        return {
            .status = FaceRecognitionStatus::Remembering,
            .rememberProgress =
                static_cast<float>(samples_.size()) / static_cast<float>(SAMPLES_TO_REMEMBER),
            .face = toResultBox(box),
        };
    }

    auto const embedding = meanOf(samples_);
    auto const known = people_.closest(embedding);
    cancelRemembering();
    if (known && known->similarity >= SAME_PERSON)
    {
        people_.refine(known->id, embedding);
        decided_ = known->id;
    }
    else
    {
        decided_ = people_.add(embedding);
    }
    recognizedFace_ = box;
    return {
        .status = FaceRecognitionStatus::Valid,
        .personId = *decided_,
        .similarity = 1.0F,
        .rememberProgress = 1.0F,
        .face = toResultBox(box),
    };
}

auto FaceRecognitionDetector::recognize(
    const cv::Mat& frame, const std::vector<FaceDetection>& faces
) -> FaceRecognitionResult
{
    if (people_.empty())
    {
        return {
            .status = FaceRecognitionStatus::Unknown,
            .face = toResultBox(normalizedBox(faces.front(), frame.size())),
        };
    }

    const FaceDetection* shown = &faces.front();
    PersonMatch best;
    bool everyoneIsStranger = true;
    bool decidedIsVisible = false;
    for (auto const& face : faces)
    {
        if (face.box.width < SMALLEST_FACE)
        {
            everyoneIsStranger = everyoneIsStranger && &face != &faces.front();
            continue;
        }

        auto const match = people_.closest(models_->embed(frame, face)).value_or(PersonMatch{});
        everyoneIsStranger = everyoneIsStranger && match.similarity < STRANGER;
        if (!isSure(match))
        {
            continue;
        }
        bool const isDecided = match.id == decided_;
        if (isDecided || (!decidedIsVisible && match.similarity > best.similarity))
        {
            shown = &face;
            best = match;
        }
        decidedIsVisible = decidedIsVisible || isDecided;
    }

    if (decidedIsVisible)
    {
        votes_ = 0;
        candidate_.reset();
    }
    else if (best.id != NOBODY)
    {
        vote(best.id);
    }
    else if (everyoneIsStranger)
    {
        vote(NOBODY);
    }

    auto const box = normalizedBox(*shown, frame.size());
    FaceRecognitionResult result{
        .status = FaceRecognitionStatus::Checking,
        .similarity = best.similarity,
        .face = toResultBox(box),
    };
    if (decided_ == NOBODY)
    {
        result.status = FaceRecognitionStatus::Unknown;
    }
    else if (decided_)
    {
        result.status = FaceRecognitionStatus::Valid;
        result.personId = *decided_;
        if (best.id == *decided_)
        {
            recognizedFace_ = box;
        }
    }
    return result;
}

void FaceRecognitionDetector::vote(
    std::uint32_t personId
)
{
    votes_ = candidate_ == personId ? votes_ + 1 : 1;
    candidate_ = personId;
    if (votes_ >= VOTES)
    {
        decided_ = personId;
        candidate_.reset();
        votes_ = 0;
    }
}

void FaceRecognitionDetector::restart()
{
    decided_.reset();
    candidate_.reset();
    votes_ = 0;
    recognizedFace_.reset();
    frameChecker_.setFrame(cv::Mat());
}

void FaceRecognitionDetector::beginRemembering()
{
    remembering_ = true;
    samples_.clear();
    sampledAt_.reset();
    frameChecker_.setFrame(cv::Mat());
}

void FaceRecognitionDetector::cancelRemembering()
{
    remembering_ = false;
    samples_.clear();
    sampledAt_.reset();
    frameChecker_.setFrame(cv::Mat());
}

auto FaceRecognitionDetector::people() const -> std::vector<std::uint32_t>
{
    return people_.ids();
}

auto FaceRecognitionDetector::forget(
    std::uint32_t personId
) -> bool
{
    if (!people_.forget(personId))
    {
        return false;
    }
    restart();
    return true;
}

void FaceRecognitionDetector::forgetEveryone()
{
    people_.clear();
    restart();
}

auto FaceRecognitionDetector::savePeople(
    const std::string& path
) const -> bool
{
    return people_.save(path);
}

auto FaceRecognitionDetector::loadPeople(
    const std::string& path
) -> bool
{
    if (!people_.load(path))
    {
        return false;
    }
    restart();
    return true;
}
