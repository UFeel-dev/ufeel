#include "EyeTracking/IrisDetection/DetectionPostProcess.hpp"
#include "EyeTracking/IrisDetection/FaceLandmark.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/imgproc.hpp"

#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifndef MODEL_DIR_PATH
#define MODEL_DIR_PATH ""
#endif // MODEL_DIR_PATH
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif // RESOURCES_DIR_PATH

namespace
{

constexpr int LANDMARK_COUNT = 468;

auto makeLandmarkOutput() -> std::vector<float>
{
    std::vector<float> output;
    for (int index = 0; index < LANDMARK_COUNT; ++index)
    {
        int const column = index % 22;
        int const row = index / 22;
        output.push_back(40.0F + (static_cast<float>(column) * 5.0F));
        output.push_back(40.0F + (static_cast<float>(row) * 5.0F));
        output.push_back(0.0F);
    }
    constexpr std::size_t leftCorner = std::size_t{33} * 3;
    constexpr std::size_t rightCorner = std::size_t{263} * 3;
    output.at(leftCorner) = 60.0F;
    output.at(leftCorner + 1) = 80.0F;
    output.at(rightCorner) = 130.0F;
    output.at(rightCorner + 1) = 80.0F;
    return output;
}

class FakeModelLoader final : public my::ModelLoader
{
public:

    std::vector<int> inputShape{1, 192, 192, 3};
    std::vector<float> output = makeLandmarkOutput();
    std::size_t outputSize = output.size() * sizeof(float);
    float* outputData = output.data();
    mutable float presence = 5.0F;
    int inferences = 0;

    [[nodiscard]] auto getInputShape(
        int /*index*/
    ) const -> std::vector<int> override
    {
        return inputShape;
    }

    [[nodiscard]] auto getOutputData(
        int index
    ) const -> float* override
    {
        return index == 1 ? &presence : outputData;
    }

    [[nodiscard]] auto getOutputSize(
        int index
    ) const -> std::size_t override
    {
        return index == 1 ? sizeof(float) : outputSize;
    }

    [[nodiscard]] auto loadOutput(
        int /*index*/
    ) const -> std::vector<float> override
    {
        return output;
    }

    void loadImageToInput(
        const cv::Mat& /*inputImage*/, int /*index*/
    ) override
    {
    }

    void runInference() override
    {
        ++inferences;
    }
};

class TestableFaceLandmark final : public my::FaceLandmark
{
public:

    explicit TestableFaceLandmark(
        std::unique_ptr<my::ModelLoader> model
    )
        : my::FaceLandmark(MODEL_DIR_PATH, std::move(model))
    {
    }

    void process()
    {
        loadImageToInput(cv::Mat(480, 640, CV_8UC3, cv::Scalar::all(128)), 0);
        runInference();
    }

    mutable int detections = 0;

protected:

    [[nodiscard]] auto detectFace(
        const std::vector<float>& /*regressor*/, const std::vector<float>& /*classificator*/
    ) const -> my::Detection override
    {
        ++detections;
        return {0.9F, CLASS_ID, cv::Rect2f(0.4F, 0.4F, 0.2F, 0.2F)};
    }
};

auto makeLandmark(
    FakeModelLoader** fake
) -> TestableFaceLandmark
{
    auto model = std::make_unique<FakeModelLoader>();
    *fake = model.get();
    return TestableFaceLandmark(std::move(model));
}

class TestFaceLandmark : public ::testing::Test
{
protected:

    void SetUp() override
    {
        landmark_ = std::make_unique<my::FaceLandmark>(MODEL_DIR_PATH);
    }

    [[nodiscard]] static auto createImage(
        int width = 640, int height = 480
    ) -> cv::Mat
    {
        return {height, width, CV_8UC3, cv::Scalar(100, 150, 200)};
    }

    auto createImageWithFace() -> bool
    {
        const cv::Mat image =
            cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);

        if (image.empty())
        {
            return false;
        }

        landmark_->loadImageToInput(image, 0);
        landmark_->runInference();

        return !landmark_->getFaceRoi().empty();
    }

    std::unique_ptr<my::FaceLandmark> landmark_;

public:

    TestFaceLandmark() = default;
    ~TestFaceLandmark() override = default;

    TestFaceLandmark(const TestFaceLandmark&) = delete;
    TestFaceLandmark(TestFaceLandmark&&) = delete;
    auto operator=(const TestFaceLandmark&) -> TestFaceLandmark& = delete;
    auto operator=(TestFaceLandmark&&) -> TestFaceLandmark& = delete;
};

} // namespace

TEST_F(
    TestFaceLandmark, ConstructorSucceedsWithValidModels
)
{
    EXPECT_NE(landmark_, nullptr);
}

TEST_F(
    TestFaceLandmark, LoadsThreeChannelImage
)
{
    auto const image = createImage();

    EXPECT_NO_THROW(landmark_->loadImageToInput(image, 0));
}

TEST_F(
    TestFaceLandmark, StoresOriginalImage
)
{
    auto const image = createImage();

    landmark_->loadImageToInput(image, 0);

    auto const original = landmark_->getOriginalImage();

    EXPECT_FALSE(original.empty());
    EXPECT_EQ(original.size(), image.size());
    EXPECT_EQ(original.type(), image.type());
}

TEST_F(
    TestFaceLandmark, ThrowsWhenLoadingEmptyImage
)
{
    cv::Mat const image;

    EXPECT_THROW(landmark_->loadImageToInput(image, 0), std::invalid_argument);
}

TEST_F(
    TestFaceLandmark, ThrowsWhenLoadingUnsupportedImageType
)
{
    cv::Mat const image(480, 640, CV_8UC1);

    EXPECT_THROW(landmark_->loadImageToInput(image, 0), std::invalid_argument);
}

TEST_F(
    TestFaceLandmark, ThrowsWhenRunningInferenceWithoutImage
)
{
    EXPECT_THROW(landmark_->runInference(), std::runtime_error);
}

TEST_F(
    TestFaceLandmark, RunsInferenceAfterLoadingImage
)
{
    auto const image = createImage();

    landmark_->loadImageToInput(image, 0);

    EXPECT_NO_THROW(landmark_->runInference());
    EXPECT_TRUE(landmark_->getFaceRoi().empty());
}

TEST_F(
    TestFaceLandmark, ReturnsZeroPointWhenNoFaceRoiExists
)
{
    EXPECT_EQ(landmark_->getFaceLandmarkAt(0), cv::Point());
}

TEST_F(
    TestFaceLandmark, ReturnsZeroPoint3DWhenNoFaceRoiExists
)
{
    EXPECT_EQ(landmark_->getFaceLandmark3DAt(0), cv::Point3f());
}

TEST_F(
    TestFaceLandmark, ReturnsEmptyVectorWhenNoFaceRoiExists
)
{
    EXPECT_TRUE(landmark_->getAllFaceLandmarks().empty());
}

TEST_F(
    TestFaceLandmark, RejectsInvalidLandmarkIndicesBeforeInference
)
{
    EXPECT_EQ(landmark_->getFaceLandmarkAt(-1), cv::Point());
    EXPECT_EQ(landmark_->getFaceLandmarkAt(468), cv::Point());
    EXPECT_EQ(landmark_->getFaceLandmark3DAt(-1), cv::Point3f());
    EXPECT_EQ(landmark_->getFaceLandmark3DAt(468), cv::Point3f());
}

TEST(
    FaceLandmarkInjectionTest, MapsLandmarksBackFromTheCrop
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    landmark.process();

    ASSERT_FALSE(landmark.getFaceRoi().empty());
    EXPECT_GT(landmark.getFacePresence(), 0.99F);
    auto const first = landmark.getFaceLandmark3DAt(0);
    auto const last = landmark.getFaceLandmark3DAt(LANDMARK_COUNT - 1);
    auto const crop = landmark.getFaceRoi();
    EXPECT_TRUE(crop.contains({static_cast<int>(first.x), static_cast<int>(first.y)}));
    EXPECT_GT(last.x, first.x);
    EXPECT_GT(last.y, first.y);
    EXPECT_EQ(
        landmark.getFaceLandmarkAt(0),
        cv::Point(static_cast<int>(std::lround(first.x)), static_cast<int>(std::lround(first.y)))
    );
    EXPECT_EQ(landmark.getAllFaceLandmarks().size(), static_cast<std::size_t>(LANDMARK_COUNT));
}

TEST(
    FaceLandmarkInjectionTest, TracksTheFaceWithoutDetectingItAgain
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);

    landmark.process();
    landmark.process();
    landmark.process();
    EXPECT_EQ(landmark.detections, 1);
    EXPECT_EQ(fake->inferences, 4);

    landmark.resetTracking();
    landmark.process();
    EXPECT_EQ(landmark.detections, 2);
}

TEST(
    FaceLandmarkInjectionTest, DropsTheFaceWhenTheModelSeesNone
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    landmark.process();
    ASSERT_FALSE(landmark.getFaceRoi().empty());

    fake->presence = -5.0F;
    landmark.process();
    EXPECT_TRUE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.getFaceLandmark3DAt(0), cv::Point3f());
    EXPECT_LT(landmark.getFacePresence(), 0.5F);

    fake->presence = 5.0F;
    landmark.process();
    EXPECT_FALSE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.detections, 3);
}

TEST(
    FaceLandmarkInjectionTest, ReturnsEmptyWhenOutputIsTooShort
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    fake->outputSize = sizeof(float);
    landmark.process();

    EXPECT_TRUE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.getFaceLandmarkAt(0), cv::Point());
    EXPECT_EQ(landmark.getFaceLandmark3DAt(0), cv::Point3f());
}

TEST(
    FaceLandmarkInjectionTest, ReturnsEmptyWhenInputShapeIsInvalid
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    fake->inputShape = {1, 0, 2};
    landmark.process();

    EXPECT_TRUE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.getFaceLandmark3DAt(0), cv::Point3f());
}

TEST(
    FaceLandmarkInjectionTest, ReturnsEmptyWhenOutputDataIsNull
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    fake->outputData = nullptr;
    landmark.process();

    EXPECT_TRUE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.getFaceLandmark3DAt(0), cv::Point3f());
}

TEST(
    FaceLandmarkInjectionTest, ReturnsEmptyWhenOutputCoordinatesAreNotFinite
)
{
    FakeModelLoader* fake = nullptr;
    auto landmark = makeLandmark(&fake);
    fake->output.at(2) = std::numeric_limits<float>::quiet_NaN();
    landmark.process();

    EXPECT_TRUE(landmark.getFaceRoi().empty());
    EXPECT_EQ(landmark.getFaceLandmarkAt(0), cv::Point());
    EXPECT_EQ(landmark.getFaceLandmark3DAt(0), cv::Point3f());
}

TEST_F(
    TestFaceLandmark, Returns468LandmarksWhenFaceIsDetected
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";

    auto const landmarks = landmark_->getAllFaceLandmarks();

    EXPECT_EQ(landmarks.size(), 468);
}

TEST_F(
    TestFaceLandmark, ReturnsLandmarkAtFirstIndexWhenFaceIsDetected
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";

    auto const point = landmark_->getFaceLandmarkAt(0);

    EXPECT_GE(point.x, 0);
    EXPECT_GE(point.y, 0);
}

TEST_F(
    TestFaceLandmark, ReturnsLandmarkAtLastIndexWhenFaceIsDetected
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";

    auto const point = landmark_->getFaceLandmarkAt(467);

    EXPECT_GE(point.x, 0);
    EXPECT_GE(point.y, 0);
}

TEST_F(
    TestFaceLandmark, ReturnsLandmarkModelOutput
)
{
    auto const output = landmark_->loadOutput();

    EXPECT_FALSE(output.empty());
}

TEST_F(
    TestFaceLandmark, LandmarkCoordinatesAreInsideOriginalImage
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";

    auto const landmarks = landmark_->getAllFaceLandmarks();

    ASSERT_EQ(landmarks.size(), 468);

    auto const image = landmark_->getOriginalImage();

    for (auto const& point : landmarks)
    {
        EXPECT_GE(point.x, 0);
        EXPECT_LT(point.x, image.cols);

        EXPECT_GE(point.y, 0);
        EXPECT_LT(point.y, image.rows);
    }
}

TEST_F(
    TestFaceLandmark, Landmark3DCoordinatesAreFinite
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";

    for (int i = 0; i < 468; ++i)
    {
        auto const point = landmark_->getFaceLandmark3DAt(i);

        EXPECT_TRUE(std::isfinite(point.x));
        EXPECT_TRUE(std::isfinite(point.y));
        EXPECT_TRUE(std::isfinite(point.z));
    }
}

TEST_F(
    TestFaceLandmark, DetectsFaceInTestImage
)
{
    EXPECT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";
    EXPECT_GT(landmark_->getFacePresence(), 0.5F);
}

TEST_F(
    TestFaceLandmark, KeepsLandmarksInPlaceWhenTheHeadRolls
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";
    std::vector<cv::Point3f> upright;
    for (int const index : {1, 33, 133, 263, 362})
    {
        upright.push_back(landmark_->getFaceLandmark3DAt(index));
    }

    auto const image =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    auto const rotation = cv::getRotationMatrix2D({256.0F, 256.0F}, 40.0, 1.0);
    cv::Mat rotated;
    cv::warpAffine(image, rotated, rotation, image.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    cv::Mat inverse;
    cv::invertAffineTransform(rotation, inverse);

    my::FaceLandmark landmark(MODEL_DIR_PATH);
    landmark.loadImageToInput(rotated, 0);
    landmark.runInference();
    ASSERT_FALSE(landmark.getFaceRoi().empty());

    std::size_t position = 0;
    for (int const index : {1, 33, 133, 263, 362})
    {
        auto const point = landmark.getFaceLandmark3DAt(index);
        std::vector<cv::Point2f> restored;
        cv::transform(std::vector<cv::Point2f>{{point.x, point.y}}, restored, inverse);
        auto const& expected = upright.at(position++);
        EXPECT_NEAR(restored.front().x, expected.x, 1.5F) << index;
        EXPECT_NEAR(restored.front().y, expected.y, 1.5F) << index;
    }
}

TEST_F(
    TestFaceLandmark, FollowsTheChosenFaceAmongTwo
)
{
    auto const image =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    ASSERT_FALSE(image.empty());
    cv::Mat const pair = image.clone();
    image(cv::Rect(120, 20, 210, 210)).copyTo(pair(cv::Rect(300, 300, 210, 210)));

    for (cv::Point2f const center : {cv::Point2f(222, 117), {402, 397}, {222, 117}})
    {
        landmark_->follow(
            cv::Rect2f((center.x - 50) / 512, (center.y - 65) / 512, 100.0F / 512, 130.0F / 512)
        );
        landmark_->loadImageToInput(pair, 0);
        landmark_->runInference();

        ASSERT_FALSE(landmark_->getFaceRoi().empty());
        auto const nose = landmark_->getFaceLandmark3DAt(1);
        EXPECT_NEAR(nose.x, center.x, 40);
        EXPECT_NEAR(nose.y, center.y, 40);
    }
}

TEST_F(
    TestFaceLandmark, KeepsTheDetectedFaceWhenNobodyIsAtTheChosenPlace
)
{
    ASSERT_TRUE(createImageWithFace()) << "No face detected in astronaut.png.";
    auto const expected = landmark_->getFaceLandmarkAt(1);

    landmark_->follow(cv::Rect2f(0.8F, 0.8F, 0.1F, 0.1F));
    ASSERT_TRUE(createImageWithFace());

    auto const found = landmark_->getFaceLandmarkAt(1);
    EXPECT_NEAR(found.x, expected.x, 3);
    EXPECT_NEAR(found.y, expected.y, 3);
}
