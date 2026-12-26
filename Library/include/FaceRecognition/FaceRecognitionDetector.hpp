#ifndef FACERECOGNITION_FACERECOGNITIONDETECTOR_HPP
#define FACERECOGNITION_FACERECOGNITIONDETECTOR_HPP

#include "Emotions/Inference/FaceDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "FaceRecognition/KnownPeople.hpp"
#include "Utils/FrameChecker.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ufeel::internal
{

class FaceModels
{
public:

    FaceModels() = default;
    virtual ~FaceModels() = default;
    FaceModels(const FaceModels&) = delete;
    auto operator=(const FaceModels&) -> FaceModels& = delete;
    FaceModels(FaceModels&&) = delete;
    auto operator=(FaceModels&&) -> FaceModels& = delete;

    [[nodiscard]] virtual auto detect(const cv::Mat& frame) -> std::vector<FaceDetection> = 0;
    [[nodiscard]] virtual auto embed(const cv::Mat& frame, const FaceDetection& face)
        -> FaceEmbedding = 0;
};

} // namespace ufeel::internal

class FaceRecognitionDetector
{
public:

    using Clock = std::chrono::steady_clock;

    explicit FaceRecognitionDetector(const std::string& modelDirectory);
    explicit FaceRecognitionDetector(std::unique_ptr<ufeel::internal::FaceModels> models);
    ~FaceRecognitionDetector();

    FaceRecognitionDetector(const FaceRecognitionDetector&) = delete;
    auto operator=(const FaceRecognitionDetector&) -> FaceRecognitionDetector& = delete;
    FaceRecognitionDetector(FaceRecognitionDetector&&) = delete;
    auto operator=(FaceRecognitionDetector&&) -> FaceRecognitionDetector& = delete;

    auto process(const cv::Mat& frame, Clock::time_point now = Clock::now())
        -> FaceRecognitionResult;

    /** The recognized person's face in the last frame, normalized, none while in doubt. */
    [[nodiscard]] auto recognizedFace() const -> const std::optional<cv::Rect2f>&;

    void beginRemembering();
    void cancelRemembering();
    [[nodiscard]] auto people() const -> std::vector<std::uint32_t>;
    auto forget(std::uint32_t personId) -> bool;
    void forgetEveryone();
    [[nodiscard]] auto savePeople(const std::string& path) const -> bool;
    [[nodiscard]] auto loadPeople(const std::string& path) -> bool;

private:

    [[nodiscard]] auto analyze(const cv::Mat& frame, Clock::time_point now)
        -> FaceRecognitionResult;
    [[nodiscard]] auto
    remember(const cv::Mat& frame, const std::vector<FaceDetection>& faces, Clock::time_point now)
        -> FaceRecognitionResult;
    [[nodiscard]] auto recognize(const cv::Mat& frame, const std::vector<FaceDetection>& faces)
        -> FaceRecognitionResult;
    void vote(std::uint32_t personId);
    void restart();

    std::unique_ptr<ufeel::internal::FaceModels> models_;
    KnownPeople people_;

    bool remembering_ = false;
    std::vector<FaceEmbedding> samples_;
    std::optional<Clock::time_point> sampledAt_;

    std::optional<std::uint32_t> decided_;
    std::optional<std::uint32_t> candidate_;
    int votes_ = 0;
    std::optional<Clock::time_point> seenAt_;
    std::optional<cv::Rect2f> recognizedFace_;
    FrameChecker<FaceRecognitionResult> frameChecker_;
};

#endif // FACERECOGNITION_FACERECOGNITIONDETECTOR_HPP
