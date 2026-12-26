#ifndef LIBRARY_EYETRACKING_TESTSUPPORT_SIMULATEDFACE_HPP
#define LIBRARY_EYETRACKING_TESTSUPPORT_SIMULATEDFACE_HPP

#include "EyeTracking/EyeTrackingDetector.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <random>
#include <utility>
#include <vector>

struct SimulatedHeadPose
{
    double yaw = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
    cv::Vec3d position{0.0, 60.0, 600.0};
};

struct SimulatedScreen
{
    double width = 520.0;
    double height = 320.0;
    double cameraAboveTop = 10.0;

    [[nodiscard]] auto pointAt(
        cv::Point2d target
    ) const -> cv::Vec3d
    {
        return {(0.5 - target.x) * width, cameraAboveTop + (target.y * height), 0.0};
    }
};

class SimulatedFace final : public ufeel::internal::EyeTrackingLandmarkProvider
{
public:

    static constexpr int FRAME_WIDTH = 640;
    static constexpr int FRAME_HEIGHT = 480;

    explicit SimulatedFace(
        std::uint32_t seed = 7
    )
        : random_(seed)
    {
        place(33, {-46.0, -1.0, 13.0});
        place(133, {-18.0, 0.0, 7.0});
        place(263, {46.0, -1.0, 13.0});
        place(362, {18.0, 0.0, 7.0});
        place(10, {0.0, -82.0, 14.0});
        place(151, {0.0, -62.0, 6.0});
        place(9, {0.0, -38.0, 2.0});
        place(8, {0.0, -24.0, 0.0});
        place(168, {0.0, -12.0, -3.0});
        place(6, {0.0, 0.0, -7.0});
        place(197, {0.0, 12.0, -12.0});
        place(195, {0.0, 22.0, -17.0});
        place(5, {0.0, 30.0, -21.0});
        place(4, {0.0, 38.0, -25.0});
        place(1, {0.0, 41.0, -26.0});
        place(152, {0.0, 118.0, 6.0});
        mirror(234, 454, {-72.0, 8.0, 42.0});
        mirror(127, 356, {-70.0, -12.0, 46.0});
        mirror(93, 323, {-70.0, 30.0, 40.0});
        mirror(58, 288, {-56.0, 76.0, 34.0});
        mirror(21, 251, {-62.0, -46.0, 32.0});
        mirror(54, 284, {-50.0, -62.0, 22.0});
        mirror(103, 332, {-38.0, -73.0, 16.0});
        mirror(67, 297, {-22.0, -79.0, 13.0});
        mirror(109, 338, {-10.0, -81.0, 13.0});
        mirror(98, 327, {-13.0, 38.0, -10.0});
        mirror(129, 358, {-15.0, 30.0, -8.0});
        mirror(64, 294, {-15.0, 35.0, -6.0});
        mirror(50, 280, {-46.0, 30.0, 8.0});
        mirror(116, 345, {-56.0, 18.0, 18.0});
        mirror(123, 352, {-50.0, 36.0, 12.0});
        mirror(117, 346, {-48.0, 14.0, 12.0});
        mirror(70, 300, {-48.0, -20.0, 4.0});
        mirror(105, 334, {-32.0, -24.0, 0.0});
        mirror(107, 336, {-14.0, -22.0, -1.0});
    }

    SimulatedHeadPose pose;
    SimulatedScreen screen;
    cv::Point2d target{0.5, 0.5};
    double focalLength = 600.0;
    double centerToPupil = 10.5;
    double kappaX = 0.07;
    double kappaY = 0.02;
    double landmarkNoise = 0.35;
    double depthNoise = 1.0;
    double irisNoise = 0.2;
    // ! measured on real video, the eye contour follows the iris, which barely moves vertically
    double contourFollowsIris = 0.33;
    double verticalIrisResponse = 0.28;
    double leftEyelidOpening = 1.0;
    double rightEyelidOpening = 1.0;
    bool faceVisible = true;
    bool leftEyeAvailable = true;
    std::size_t leftIrisCount = 5;
    std::map<int, cv::Point3f> overrides;
    int trackingResets = 0;

    void setEyelidOpening(
        double opening
    )
    {
        leftEyelidOpening = opening;
        rightEyelidOpening = opening;
    }

    void faceScreenPoint(
        cv::Point2d point
    )
    {
        cv::Vec3d const direction = screen.pointAt(point) - pose.position;
        pose.yaw = std::atan2(-direction(0), -direction(2));
        pose.pitch = std::atan2(-direction(1), std::hypot(direction(0), direction(2)));
        pose.roll = 0.0;
    }

    [[nodiscard]] auto eyeCenter() const -> cv::Vec3d
    {
        return pose.position;
    }

    void loadImageToInput(
        const cv::Mat& frame
    ) override
    {
        static_cast<void>(frame);
    }

    void resetTracking() override
    {
        ++trackingResets;
    }

    void runInference() override
    {
        if (!faceVisible)
        {
            return;
        }
        auto const rotation = rotationMatrix();
        for (std::size_t index = 0; index < defined_.size(); ++index)
        {
            if (defined_.at(index))
            {
                face_.at(index) =
                    project(toCamera(rotation, headPoints_.at(index)), landmarkNoise, depthNoise);
            }
        }
        for (bool const leftEye : {true, false})
        {
            simulateEye(rotation, leftEye);
        }
        followIris();
        for (auto const& [index, point] : overrides)
        {
            face_.at(static_cast<std::size_t>(index)) = point;
        }
    }

    [[nodiscard]] auto getFaceRoi() const -> cv::Rect override
    {
        return faceVisible ? cv::Rect(200, 100, 240, 280) : cv::Rect{};
    }

    [[nodiscard]] auto getAllEyeLandmarks(
        bool leftEye, bool iris
    ) const -> std::vector<cv::Point2f> override
    {
        if (!faceVisible)
        {
            return {};
        }
        if (iris)
        {
            auto const& points = leftEye ? leftIris_ : rightIris_;
            auto const count = leftEye ? leftIrisCount : points.size();
            return {points.begin(), points.begin() + static_cast<std::ptrdiff_t>(count)};
        }
        return leftEye ? leftContour_ : rightContour_;
    }

    [[nodiscard]] auto getEyeRoi(
        bool leftEye
    ) const -> cv::Rect override
    {
        return faceVisible && (!leftEye || leftEyeAvailable) ? cv::Rect(0, 0, 40, 40) : cv::Rect{};
    }

    [[nodiscard]] auto getFaceLandmarkAt(
        int index
    ) const -> cv::Point2f override
    {
        auto const& point = face_.at(static_cast<std::size_t>(index));
        return {point.x, point.y};
    }

    [[nodiscard]] auto getFaceLandmark3DAt(
        int index
    ) const -> cv::Point3f override
    {
        return face_.at(static_cast<std::size_t>(index));
    }

private:

    static constexpr std::size_t LANDMARK_COUNT = 468;
    static constexpr double EYEBALL_X = 32.0;
    static constexpr double EYEBALL_Z = 13.0;
    static constexpr double IRIS_RADIUS = 5.9;

    void place(
        int index, const cv::Vec3d& point
    )
    {
        headPoints_.at(static_cast<std::size_t>(index)) = point;
        defined_.at(static_cast<std::size_t>(index)) = true;
    }

    void mirror(
        int right, int left, const cv::Vec3d& point
    )
    {
        place(right, point);
        place(left, {-point(0), point(1), point(2)});
    }

    [[nodiscard]] auto rotationMatrix() const -> cv::Matx33d
    {
        double const cy = std::cos(pose.yaw);
        double const sy = std::sin(pose.yaw);
        double const cp = std::cos(pose.pitch);
        double const sp = std::sin(pose.pitch);
        double const cr = std::cos(pose.roll);
        double const sr = std::sin(pose.roll);
        cv::Matx33d const yaw(cy, 0.0, sy, 0.0, 1.0, 0.0, -sy, 0.0, cy);
        cv::Matx33d const pitch(1.0, 0.0, 0.0, 0.0, cp, sp, 0.0, -sp, cp);
        cv::Matx33d const roll(cr, -sr, 0.0, sr, cr, 0.0, 0.0, 0.0, 1.0);
        return yaw * pitch * roll;
    }

    [[nodiscard]] auto toCamera(
        const cv::Matx33d& rotation, const cv::Vec3d& headPoint
    ) const -> cv::Vec3d
    {
        return (rotation * headPoint) + pose.position;
    }

    [[nodiscard]] auto project(
        const cv::Vec3d& point, double noise, double zNoise
    ) -> cv::Point3f
    {
        std::normal_distribution<double> gaussian(0.0, 1.0);
        double const distance = cv::norm(pose.position);
        double const depth = (point - pose.position).dot(pose.position * (1.0 / distance));
        return {
            static_cast<float>(
                (focalLength * point(0) / point(2)) + (FRAME_WIDTH / 2.0) +
                (noise * gaussian(random_))
            ),
            static_cast<float>(
                (focalLength * point(1) / point(2)) + (FRAME_HEIGHT / 2.0) +
                (noise * gaussian(random_))
            ),
            static_cast<float>((depth * focalLength / distance) + (zNoise * gaussian(random_))),
        };
    }

    [[nodiscard]] auto project2d(
        const cv::Vec3d& point, double noise
    ) -> cv::Point2f
    {
        auto const projected = project(point, noise, 0.0);
        return {projected.x, projected.y};
    }

    void followIris()
    {
        for (bool const leftEye : {true, false})
        {
            auto const& shift = leftEye ? leftIrisShift_ : rightIrisShift_;
            for (auto& point : leftEye ? leftContour_ : rightContour_)
            {
                point += static_cast<float>(contourFollowsIris) * shift;
            }
        }
    }

    void simulateEye(
        const cv::Matx33d& rotation, bool leftEye
    )
    {
        double const side = leftEye ? 1.0 : -1.0;
        cv::Vec3d const eyeball = toCamera(rotation, {side * EYEBALL_X, 0.0, EYEBALL_Z});
        cv::Vec3d visual = screen.pointAt(target) - eyeball;
        visual *= 1.0 / cv::norm(visual);
        double const yaw = std::atan2(visual(0), -visual(2)) + (side * kappaX);
        double const pitch = std::atan2(visual(1), std::hypot(visual(0), visual(2))) + kappaY;
        cv::Vec3d const optical(
            std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)
        );
        cv::Vec3d const inHead = rotation.t() * (centerToPupil * optical);
        cv::Vec3d const pupil = eyeball + (centerToPupil * optical);
        cv::Vec3d across = optical.cross(cv::Vec3d(0.0, 1.0, 0.0));
        across *= 1.0 / cv::norm(across);
        cv::Vec3d const up = optical.cross(across);

        auto& iris = leftEye ? leftIris_ : rightIris_;
        iris.at(0) = project2d(pupil, irisNoise);
        iris.at(1) = project2d(pupil + (IRIS_RADIUS * across), irisNoise);
        iris.at(2) = project2d(pupil + (IRIS_RADIUS * up), irisNoise);
        iris.at(3) = project2d(pupil - (IRIS_RADIUS * across), irisNoise);
        iris.at(4) = project2d(pupil - (IRIS_RADIUS * up), irisNoise);

        cv::Vec3d const corners =
            (headPoints_.at(leftEye ? 263 : 33) + headPoints_.at(leftEye ? 362 : 133)) * 0.5;
        cv::Point2d const down(-std::sin(pose.roll), std::cos(pose.roll));
        cv::Point2d const fromCorners =
            project2d(pupil, 0.0) - project2d(toCamera(rotation, corners), 0.0);
        cv::Point2f const missing = down * ((1.0 - verticalIrisResponse) * fromCorners.dot(down));
        for (auto& point : iris)
        {
            point -= missing;
        }
        double const depth = -std::hypot(inHead(1), inHead(2));
        (leftEye ? leftIrisShift_ : rightIrisShift_) =
            project2d(eyeball + (rotation * cv::Vec3d(inHead(0), 0.0, depth)), 0.0) -
            project2d(eyeball + (rotation * cv::Vec3d(0.0, 0.0, -centerToPupil)), 0.0);

        double const lidShift = inHead(1);
        int const outer = leftEye ? 263 : 33;
        int const inner = leftEye ? 362 : 133;
        int const upperIndex = leftEye ? 386 : 159;
        int const lowerIndex = leftEye ? 374 : 145;
        int const upperSecond = leftEye ? 387 : 158;
        int const lowerSecond = leftEye ? 373 : 153;
        double const opening = leftEye ? leftEyelidOpening : rightEyelidOpening;
        double const lowerLidHeight = 5.0;
        double const upperLidHeight = lowerLidHeight - ((10.5 - (0.37 * lidShift)) * opening);
        cv::Vec3d const upper(side * EYEBALL_X, upperLidHeight, 6.0);
        cv::Vec3d const lower(side * EYEBALL_X, lowerLidHeight, 7.0);
        face_.at(static_cast<std::size_t>(upperIndex)) =
            project(toCamera(rotation, upper), landmarkNoise, depthNoise);
        face_.at(static_cast<std::size_t>(lowerIndex)) =
            project(toCamera(rotation, lower), landmarkNoise, depthNoise);
        face_.at(static_cast<std::size_t>(upperSecond)) = project(
            toCamera(rotation, upper - cv::Vec3d(side * 4.0, 0.0, 0.0)), landmarkNoise, depthNoise
        );
        face_.at(static_cast<std::size_t>(lowerSecond)) = project(
            toCamera(rotation, lower - cv::Vec3d(side * 4.0, 0.0, 0.0)), landmarkNoise, depthNoise
        );

        cv::Vec3d const first = headPoints_.at(static_cast<std::size_t>(leftEye ? inner : outer));
        cv::Vec3d const second = headPoints_.at(static_cast<std::size_t>(leftEye ? outer : inner));
        auto& contour = leftEye ? leftContour_ : rightContour_;
        contour.assign(71, project2d(toCamera(rotation, (first + second) * 0.5), 0.0));
        for (int index = 0; index <= 15; ++index)
        {
            double const fraction = (index <= 8 ? index : index - 8) / 8.0;
            bool const lowerLid = index < 8;
            cv::Vec3d point = first + ((second - first) * fraction);
            if (index != 0 && index != 8)
            {
                double const bulge = std::sin(fraction * std::numbers::pi);
                point(1) = lowerLid ? point(1) + (bulge * (lower(1) - point(1)))
                                    : point(1) + (bulge * (upper(1) - point(1)));
                point(2) -= bulge * 0.5;
            }
            contour.at(static_cast<std::size_t>(index)) =
                project2d(toCamera(rotation, point), landmarkNoise);
        }
    }

    std::mt19937 random_;
    std::array<cv::Vec3d, LANDMARK_COUNT> headPoints_{};
    std::array<bool, LANDMARK_COUNT> defined_{};
    std::array<cv::Point3f, LANDMARK_COUNT> face_{};
    std::array<cv::Point2f, 5> leftIris_{};
    std::array<cv::Point2f, 5> rightIris_{};
    cv::Point2f leftIrisShift_;
    cv::Point2f rightIrisShift_;
    std::vector<cv::Point2f> leftContour_;
    std::vector<cv::Point2f> rightContour_;
};

#endif // LIBRARY_EYETRACKING_TESTSUPPORT_SIMULATEDFACE_HPP
