#ifndef EYETRACKING_EYETRACKINGGEOMETRY_HPP
#define EYETRACKING_EYETRACKINGGEOMETRY_HPP

#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <functional>
#include <optional>

struct HeadPose
{
    cv::Vec3d origin;
    cv::Vec3d right;
    cv::Vec3d down;
    cv::Vec3d back;
    double yaw = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
    double scale = 0.0;

    [[nodiscard]] auto toHead(const cv::Vec3d& point) const -> cv::Vec3d;
    [[nodiscard]] auto toImage(const cv::Vec3d& point) const -> cv::Vec3d;
};

struct Eyeball
{
    cv::Vec3d center;
    double radius = 0.0;
};

struct EyeGaze
{
    cv::Vec3d direction;
    double inHeadAngle = 0.0;
};

using FaceLandmarkLookup = std::function<cv::Point3f(int)>;

[[nodiscard]] auto estimateHeadPose(const FaceLandmarkLookup& landmark) -> std::optional<HeadPose>;

[[nodiscard]] auto measureEyeball(
    const HeadPose& head,
    cv::Point3f outerCorner,
    cv::Point3f innerCorner,
    cv::Point2f contourCorner1,
    cv::Point2f contourCorner2
) -> std::optional<Eyeball>;

[[nodiscard]] auto estimateEyeGaze(const HeadPose& head, const Eyeball& eyeball, cv::Point2f iris)
    -> std::optional<EyeGaze>;

[[nodiscard]] auto yawOf(const cv::Vec3d& direction) -> double;
[[nodiscard]] auto pitchOf(const cv::Vec3d& direction) -> double;
[[nodiscard]] auto directionOf(double yaw, double pitch) -> cv::Vec3d;

#endif // EYETRACKING_EYETRACKINGGEOMETRY_HPP
