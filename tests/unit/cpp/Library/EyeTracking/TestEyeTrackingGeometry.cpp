#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "Library/EyeTracking/TestSupport/SimulatedFace.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <limits>
#include <numbers>
#include <optional>

namespace
{

constexpr double DEGREE = std::numbers::pi / 180.0;

void removeNoise(
    SimulatedFace& face
)
{
    face.landmarkNoise = 0.0;
    face.depthNoise = 0.0;
    face.irisNoise = 0.0;
    face.kappaX = 0.0;
    face.kappaY = 0.0;
}

auto viewOf(
    const SimulatedFace& face
) -> FaceView
{
    auto const betweenEyes = (face.getFaceLandmarkAt(33) + face.getFaceLandmarkAt(263)) * 0.5F;
    return {cv::Size(SimulatedFace::FRAME_WIDTH, SimulatedFace::FRAME_HEIGHT), betweenEyes};
}

auto headOf(
    const SimulatedFace& face
) -> std::optional<HeadPose>
{
    return estimateHeadPose([&face, view = viewOf(face)](int index) -> cv::Point3f {
        return view.toView(face.getFaceLandmark3DAt(index));
    });
}

auto gazeOf(
    const SimulatedFace& face, const HeadPose& head
) -> std::optional<EyeGaze>
{
    auto const view = viewOf(face);
    auto const eyeball = measureEyeball(
        head, view.toView(face.getFaceLandmark3DAt(263)), view.toView(face.getFaceLandmark3DAt(362))
    );
    if (!eyeball)
    {
        return std::nullopt;
    }
    return estimateEyeGaze(
        head, *eyeball, view.toView(face.getAllEyeLandmarks(true, true).at(0)), view.focalLength()
    );
}

} // namespace

TEST(
    EyeTrackingGeometryTest, ConvertsBetweenDirectionsAndAngles
)
{
    for (double const yaw : {-0.6, 0.0, 0.3})
    {
        for (double const pitch : {-0.4, 0.0, 0.5})
        {
            auto const direction = directionOf(yaw, pitch);
            EXPECT_NEAR(cv::norm(direction), 1.0, 1.0e-9);
            EXPECT_NEAR(yawOf(direction), yaw, 1.0e-9);
            EXPECT_NEAR(pitchOf(direction), pitch, 1.0e-9);
        }
    }
    EXPECT_NEAR(pitchOf(directionOf(0.0, 1.0e-6)), 1.0e-6, 1.0e-12);
    EXPECT_NEAR(pitchOf(directionOf(0.0, -1.0e-6)), -1.0e-6, 1.0e-12);
}

TEST(
    EyeTrackingGeometryTest, CentersTheViewOnTheFace
)
{
    const cv::Size frame(640, 480);
    const cv::Point2f lookAt(500.0F, 100.0F);
    const FaceView view(frame, lookAt);

    EXPECT_NEAR(cv::norm(view.toView(lookAt)), 0.0, 1.0e-3);
    EXPECT_NEAR(view.ray().x, 180.0 / view.focalLength(), 1.0e-9);
    EXPECT_NEAR(view.ray().y, -140.0 / view.focalLength(), 1.0e-9);

    const FaceView centered(frame, {320.0F, 240.0F});
    auto const near = centered.toView(cv::Point3f(420.0F, 240.0F, -100.0F));
    auto const far = centered.toView(cv::Point3f(420.0F, 240.0F, 100.0F));
    EXPECT_LT(near.x, 100.0F);
    EXPECT_GT(far.x, 100.0F);
}

TEST(
    EyeTrackingGeometryTest, MeasuresTheSameHeadAnywhereInTheFrame
)
{
    SimulatedFace face;
    removeNoise(face);
    face.pose.position = {0.0, 0.0, 600.0};
    face.runInference();
    auto const centered = headOf(face);
    ASSERT_TRUE(centered.has_value());

    double const angle = 20.0 * DEGREE;
    face.pose.position = {600.0 * std::sin(angle), 0.0, 600.0 * std::cos(angle)};
    face.pose.yaw = angle;
    face.runInference();
    auto const aside = headOf(face);
    ASSERT_TRUE(aside.has_value());
    EXPECT_NEAR(aside.value().yaw, centered.value().yaw, 3.0 * DEGREE);
}

TEST(
    EyeTrackingGeometryTest, MeasuresHeadRotationAndScale
)
{
    SimulatedFace face;
    removeNoise(face);
    face.pose.position = {0.0, 0.0, 600.0};
    face.runInference();
    auto const frontal = headOf(face);
    ASSERT_TRUE(frontal.has_value());
    EXPECT_NEAR(frontal.value().yaw, 0.0, 0.01);
    EXPECT_NEAR(frontal.value().roll, 0.0, 0.01);
    EXPECT_GT(frontal.value().scale, 30.0);
    EXPECT_NEAR(
        cv::norm(frontal.value().right.cross(frontal.value().down) - frontal.value().back),
        0.0,
        1.0e-9
    );

    face.pose.yaw = 20.0 * DEGREE;
    face.runInference();
    auto const turned = headOf(face);
    ASSERT_TRUE(turned.has_value());
    EXPECT_NEAR(std::abs(turned.value().yaw - frontal.value().yaw), 20.0 * DEGREE, 1.5 * DEGREE);
    EXPECT_NEAR(turned.value().scale, frontal.value().scale, frontal.value().scale * 0.03);

    face.pose.yaw = 0.0;
    face.pose.roll = 25.0 * DEGREE;
    face.runInference();
    auto const rolled = headOf(face);
    ASSERT_TRUE(rolled.has_value());
    EXPECT_NEAR(std::abs(rolled.value().roll), 25.0 * DEGREE, 1.0 * DEGREE);

    face.pose.roll = 0.0;
    face.pose.position(2) = 900.0;
    face.runInference();
    auto const distant = headOf(face);
    ASSERT_TRUE(distant.has_value());
    EXPECT_NEAR(distant.value().scale / frontal.value().scale, 600.0 / 900.0, 0.02);
}

TEST(
    EyeTrackingGeometryTest, RejectsUnusableHeadLandmarks
)
{
    EXPECT_FALSE(estimateHeadPose([](int) -> cv::Point3f { return {}; }));

    SimulatedFace face;
    removeNoise(face);
    face.runInference();
    EXPECT_FALSE(estimateHeadPose([&face](int index) -> cv::Point3f {
        return index == 151 ? cv::Point3f(std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F)
                            : face.getFaceLandmark3DAt(index);
    }));
}

TEST(
    EyeTrackingGeometryTest, KeepsTheGazeWhenTheHeadTurnsAndTheEyesCompensate
)
{
    SimulatedFace face;
    removeNoise(face);
    face.target = {0.5, 0.5};
    face.faceScreenPoint(face.target);
    face.runInference();
    auto const head = headOf(face);
    ASSERT_TRUE(head.has_value());
    auto const reference = gazeOf(face, head.value());
    ASSERT_TRUE(reference.has_value());

    for (double const yaw : {-15.0, 15.0})
    {
        face.faceScreenPoint(face.target);
        face.pose.yaw += yaw * DEGREE;
        face.runInference();
        auto const turnedHead = headOf(face);
        ASSERT_TRUE(turnedHead.has_value());
        auto const gaze = gazeOf(face, turnedHead.value());
        ASSERT_TRUE(gaze.has_value());
        double const headChange = std::abs(turnedHead.value().yaw - head.value().yaw);
        double const gazeChange =
            std::abs(yawOf(gaze.value().direction) - yawOf(reference.value().direction));
        EXPECT_GT(headChange, 14.0 * DEGREE);
        EXPECT_LT(gazeChange, 0.25 * headChange);
    }
}

TEST(
    EyeTrackingGeometryTest, FollowsTheIrisAcrossTheEyeball
)
{
    SimulatedFace face;
    removeNoise(face);
    face.faceScreenPoint({0.5, 0.5});
    double previousYaw = std::numeric_limits<double>::lowest();
    for (double const x : {0.9, 0.5, 0.1})
    {
        face.target = {x, 0.5};
        face.runInference();
        auto const head = headOf(face);
        ASSERT_TRUE(head.has_value());
        auto const gaze = gazeOf(face, head.value());
        ASSERT_TRUE(gaze.has_value());
        EXPECT_NEAR(cv::norm(gaze.value().direction), 1.0, 1.0e-9);
        EXPECT_LT(gaze.value().direction(2), 0.0);
        EXPECT_GT(yawOf(gaze.value().direction), previousYaw);
        previousYaw = yawOf(gaze.value().direction);
    }
}

TEST(
    EyeTrackingGeometryTest, ClampsAnIrisOutsideTheEyeball
)
{
    SimulatedFace face;
    removeNoise(face);
    face.runInference();
    auto const head = headOf(face);
    ASSERT_TRUE(head.has_value());
    auto const view = viewOf(face);
    auto const eyeball = measureEyeball(
        head.value(),
        view.toView(face.getFaceLandmark3DAt(263)),
        view.toView(face.getFaceLandmark3DAt(362))
    );
    ASSERT_TRUE(eyeball.has_value());
    auto const center = head.value().toImage(eyeball.value().center);

    auto const gaze = estimateEyeGaze(
        head.value(), eyeball.value(), {center(0) + 40.0, center(1)}, view.focalLength()
    );
    ASSERT_TRUE(gaze.has_value());
    EXPECT_NEAR(cv::norm(gaze.value().direction), 1.0, 1.0e-9);
    EXPECT_GT(gaze.value().inHeadAngle, 1.2);

    EXPECT_FALSE(estimateEyeGaze(
        head.value(),
        eyeball.value(),
        {std::numeric_limits<double>::quiet_NaN(), 0.0},
        view.focalLength()
    ));
    EXPECT_FALSE(measureEyeball(
        head.value(),
        view.toView(face.getFaceLandmark3DAt(263)),
        view.toView(face.getFaceLandmark3DAt(263))
    ));
}
