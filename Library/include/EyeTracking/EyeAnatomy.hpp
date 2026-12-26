#ifndef EYETRACKING_EYEANATOMY_HPP
#define EYETRACKING_EYEANATOMY_HPP

#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

inline constexpr std::size_t EYE_COUNT = 2;

struct EyeObservation
{
    Eyeball eyeball;
    cv::Point2d iris;
    double lidOffset = 0.0;
    double irisOffset = 0.0;
    double visibility = 0.0;
};

struct FaceObservation
{
    FaceView view;
    HeadPose head;
    std::array<EyeObservation, EYE_COUNT> eyes;
    double relativeScale = 0.0;
};

struct EyeAnatomy
{
    std::array<Eyeball, EYE_COUNT> eyeballs;
    std::array<double, EYE_COUNT> restingYaw{};
    double restingPitch = 0.0;
};

struct BinocularGaze
{
    double yaw = 0.0;
    double eyePitch = 0.0;
    double inHeadAngle = 0.0;
};

[[nodiscard]] auto measureEyeAnatomy(const std::vector<FaceObservation>& observations)
    -> std::optional<EyeAnatomy>;

[[nodiscard]] auto
estimateBinocularGaze(const FaceObservation& observation, const EyeAnatomy& anatomy)
    -> std::optional<BinocularGaze>;

class EyeAnatomyTracker
{
public:

    static constexpr std::size_t MEMORY = 1800;

    auto update(const FaceObservation& observation) -> const EyeAnatomy&;
    void reset();

private:

    EyeAnatomy anatomy_;
    std::size_t count_ = 0;
    std::size_t disparityCount_ = 0;
};

#endif // EYETRACKING_EYEANATOMY_HPP
