#include "Emotions/Inference/FaceDetector.hpp"
#include "FaceRecognition/FaceRecognitionDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "FaceRecognition/KnownPeople.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr std::size_t ANNA = 0;
constexpr std::size_t BEN = 1;
constexpr std::size_t STRANGER = 50;
constexpr std::size_t NOBODY_IN_PARTICULAR = 100;
constexpr auto STEP = std::chrono::milliseconds(200);

struct SeenFace
{
    std::size_t who = 0;
    float similarity = 1.0F;
    cv::Rect2f box{200.0F, 100.0F, 120.0F, 150.0F};
};

class FakeFaceModels final : public ufeel::internal::FaceModels
{
public:

    auto detect(
        const cv::Mat& /*frame*/
    ) -> std::vector<FaceDetection> override
    {
        std::vector<FaceDetection> detections;
        for (std::size_t index = 0; index < faces.size(); ++index)
        {
            FaceDetection detection{.box = faces.at(index).box, .leftEye = {}, .rightEye = {}};
            detection.landmarks.at(0).x = static_cast<float>(index);
            detections.push_back(detection);
        }
        return detections;
    }

    auto embed(
        const cv::Mat& /*frame*/, const FaceDetection& face
    ) -> FaceEmbedding override
    {
        ++embedded;
        auto const& seen = faces.at(static_cast<std::size_t>(face.landmarks.at(0).x));
        FaceEmbedding embedding{};
        embedding.at(NOBODY_IN_PARTICULAR) = std::sqrt(1.0F - (seen.similarity * seen.similarity));
        embedding.at(seen.who) = seen.similarity;
        return embedding;
    }

    std::vector<SeenFace> faces;
    int embedded = 0;
};

class FaceRecognitionDetectorTest : public ::testing::Test
{
protected:

    auto see(
        std::vector<SeenFace> faces
    ) -> FaceRecognitionResult
    {
        models_->faces = std::move(faces);
        now_ += STEP;
        frame_.at<std::uint8_t>(0, 0) = static_cast<std::uint8_t>(++shade_);
        return detector_.process(frame_, now_);
    }

    auto see(
        const std::vector<SeenFace>& faces, int times
    ) -> FaceRecognitionResult
    {
        FaceRecognitionResult result;
        for (int time = 0; time < times; ++time)
        {
            result = see(faces);
        }
        return result;
    }

    void leave()
    {
        now_ += std::chrono::seconds(3);
    }

    auto remember(
        std::size_t who
    ) -> std::uint32_t
    {
        detector_.beginRemembering();
        auto const id = see({{.who = who}}, 10).personId;
        leave();
        return id;
    }

    std::unique_ptr<FakeFaceModels> owned_ = std::make_unique<FakeFaceModels>();
    FakeFaceModels* models_ = owned_.get();
    FaceRecognitionDetector detector_{std::move(owned_)};
    cv::Mat frame_ = cv::Mat::zeros(480, 640, CV_8UC3);
    FaceRecognitionDetector::Clock::time_point now_ = FaceRecognitionDetector::Clock::now();
    int shade_ = 0;
};

} // namespace

TEST_F(
    FaceRecognitionDetectorTest, NeedsItsModels
)
{
    EXPECT_THROW(FaceRecognitionDetector{std::string("missing")}, std::runtime_error);
    EXPECT_THROW(
        FaceRecognitionDetector{std::unique_ptr<ufeel::internal::FaceModels>{}},
        std::invalid_argument
    );
}

TEST_F(
    FaceRecognitionDetectorTest, ReportsAMissingFrameOrFace
)
{
    EXPECT_EQ(detector_.process(cv::Mat{}).status, FaceRecognitionStatus::FrameUnavailable);
    EXPECT_EQ(see({}).status, FaceRecognitionStatus::FaceUnavailable);
}

TEST_F(
    FaceRecognitionDetectorTest, DescribesNoFaceWhileNobodyIsRemembered
)
{
    auto const result = see({{.who = ANNA}});

    EXPECT_EQ(result.status, FaceRecognitionStatus::Unknown);
    EXPECT_FLOAT_EQ(result.face.x, 200.0F / 640.0F);
    EXPECT_EQ(models_->embedded, 0);
}

TEST_F(
    FaceRecognitionDetectorTest, RemembersThenRecognizesAfterSeveralFrames
)
{
    detector_.beginRemembering();
    auto result = see({{.who = ANNA}}, 5);
    EXPECT_EQ(result.status, FaceRecognitionStatus::Remembering);
    EXPECT_FLOAT_EQ(result.rememberProgress, 0.5F);
    result = see({{.who = ANNA}}, 5);
    EXPECT_EQ(result.status, FaceRecognitionStatus::Valid);
    auto const anna = result.personId;
    EXPECT_EQ(detector_.people(), std::vector<std::uint32_t>{anna});

    leave();
    EXPECT_EQ(see({{.who = ANNA, .similarity = 0.7F}}, 2).status, FaceRecognitionStatus::Checking);
    EXPECT_FALSE(detector_.recognizedFace().has_value());
    result = see({{.who = ANNA, .similarity = 0.7F}});
    EXPECT_EQ(result.status, FaceRecognitionStatus::Valid);
    EXPECT_EQ(result.personId, anna);
    EXPECT_FLOAT_EQ(result.similarity, 0.7F);
    EXPECT_TRUE(detector_.recognizedFace().has_value());
}

TEST_F(
    FaceRecognitionDetectorTest, AStrangerIsUnknown
)
{
    remember(ANNA);

    EXPECT_EQ(see({{.who = STRANGER}}, 2).status, FaceRecognitionStatus::Checking);
    auto const result = see({{.who = STRANGER}});
    EXPECT_EQ(result.status, FaceRecognitionStatus::Unknown);
    EXPECT_EQ(result.personId, 0U);
}

TEST_F(
    FaceRecognitionDetectorTest, ADoubtfulFaceIsNeverNamed
)
{
    remember(ANNA);

    EXPECT_EQ(
        see({{.who = ANNA, .similarity = 0.45F}}, 30).status, FaceRecognitionStatus::Checking
    );
}

TEST_F(
    FaceRecognitionDetectorTest, AFaceBetweenTwoPeopleIsNeverNamed
)
{
    remember(ANNA);
    remember(NOBODY_IN_PARTICULAR);

    EXPECT_EQ(
        see({{.who = ANNA, .similarity = 0.7071F}}, 30).status, FaceRecognitionStatus::Checking
    );
}

TEST_F(
    FaceRecognitionDetectorTest, TellsPeopleApartAndSwitchesOnlyAfterSeveralFrames
)
{
    auto const anna = remember(ANNA);
    auto const ben = remember(BEN);
    EXPECT_NE(anna, ben);

    EXPECT_EQ(see({{.who = ANNA}}, 3).personId, anna);
    EXPECT_EQ(see({{.who = BEN}}, 2).personId, anna);
    EXPECT_FALSE(detector_.recognizedFace().has_value());
    EXPECT_EQ(see({{.who = BEN}}).personId, ben);
}

TEST_F(
    FaceRecognitionDetectorTest, KeepsThePlayerWhenSomebodyCloserAppears
)
{
    auto const anna = remember(ANNA);
    auto const ben = remember(BEN);
    see({{.who = ANNA}}, 3);

    cv::Rect2f const closer(20.0F, 20.0F, 300.0F, 400.0F);
    auto result = see({{.who = BEN, .box = closer}, {.who = ANNA}}, 20);
    EXPECT_EQ(result.personId, anna);
    EXPECT_FLOAT_EQ(detector_.recognizedFace().value_or(cv::Rect2f()).x, 200.0F / 640.0F);
    result = see({{.who = STRANGER, .box = closer}, {.who = ANNA}}, 20);
    EXPECT_EQ(result.personId, anna);

    EXPECT_EQ(see({{.who = BEN, .box = closer}}, 3).personId, ben);
}

TEST_F(
    FaceRecognitionDetectorTest, StartsAgainAfterAnAbsence
)
{
    auto const anna = remember(ANNA);
    EXPECT_EQ(see({{.who = ANNA}}, 3).personId, anna);

    EXPECT_EQ(see({}, 2).status, FaceRecognitionStatus::FaceUnavailable);
    EXPECT_EQ(see({{.who = ANNA}}).personId, anna);

    leave();
    EXPECT_EQ(see({{.who = ANNA}}).status, FaceRecognitionStatus::Checking);
}

TEST_F(
    FaceRecognitionDetectorTest, AFarFaceDecidesNothing
)
{
    remember(ANNA);
    cv::Rect2f const far(10.0F, 10.0F, 30.0F, 40.0F);

    EXPECT_EQ(see({{.who = ANNA, .box = far}}, 10).status, FaceRecognitionStatus::Checking);
}

TEST_F(
    FaceRecognitionDetectorTest, RemembersOneFaceAtATime
)
{
    detector_.beginRemembering();
    auto result = see({{.who = ANNA}, {.who = BEN, .box = {400.0F, 100.0F, 120.0F, 150.0F}}}, 20);
    EXPECT_FLOAT_EQ(result.rememberProgress, 0.0F);

    see({{.who = ANNA}}, 6);
    result = see({{.who = BEN}});
    EXPECT_FLOAT_EQ(result.rememberProgress, 0.1F);

    detector_.cancelRemembering();
    EXPECT_EQ(see({{.who = BEN}}).status, FaceRecognitionStatus::Unknown);
    EXPECT_TRUE(detector_.people().empty());
}

TEST_F(
    FaceRecognitionDetectorTest, RememberingTheSamePersonTwiceKeepsTheId
)
{
    auto const anna = remember(ANNA);

    EXPECT_EQ(remember(ANNA), anna);
    EXPECT_EQ(detector_.people().size(), 1U);
}

TEST_F(
    FaceRecognitionDetectorTest, RememberingAPersonKnownTwiceAddsNobody
)
{
    auto const anna = remember(ANNA);
    detector_.beginRemembering();
    see({{.who = ANNA, .similarity = 0.4F}}, 10);
    leave();
    ASSERT_EQ(detector_.people().size(), 2U);

    detector_.beginRemembering();
    EXPECT_EQ(see({{.who = ANNA, .similarity = 0.85F}}, 10).personId, anna);
    EXPECT_EQ(detector_.people().size(), 2U);
}

TEST_F(
    FaceRecognitionDetectorTest, Forgets
)
{
    auto const anna = remember(ANNA);
    auto const ben = remember(BEN);
    see({{.who = ANNA}}, 3);

    EXPECT_TRUE(detector_.forget(anna));
    EXPECT_FALSE(detector_.forget(anna));
    EXPECT_FALSE(detector_.recognizedFace().has_value());
    EXPECT_EQ(see({{.who = ANNA}}, 3).status, FaceRecognitionStatus::Unknown);
    EXPECT_EQ(detector_.people(), std::vector<std::uint32_t>{ben});

    detector_.forgetEveryone();
    EXPECT_TRUE(detector_.people().empty());
}

TEST_F(
    FaceRecognitionDetectorTest, TheSameFrameVotesOnce
)
{
    remember(ANNA);
    see({{.who = ANNA}});
    for (int time = 0; time < 10; ++time)
    {
        now_ += STEP;
        EXPECT_EQ(detector_.process(frame_, now_).status, FaceRecognitionStatus::Checking);
    }
}

TEST(
    FaceRecognitionModelTest, RecognizesTheSameFaceInOtherConditions
)
{
    auto const photo = cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png");
    ASSERT_FALSE(photo.empty());
    FaceRecognitionDetector detector{std::string(EMOTIONS_MODEL_DIR_PATH)};
    auto now = FaceRecognitionDetector::Clock::now();
    auto const process = [&](const cv::Mat& frame) -> FaceRecognitionResult {
        now += STEP;
        return detector.process(frame, now);
    };
    auto const shaded = [&photo](double contrast, int brightness) -> cv::Mat {
        cv::Mat frame;
        photo.convertTo(frame, -1, contrast, brightness);
        return frame;
    };

    detector.beginRemembering();
    FaceRecognitionResult result;
    for (int brightness = 0; brightness < 10; ++brightness)
    {
        result = process(shaded(1.0, brightness));
    }
    ASSERT_EQ(result.status, FaceRecognitionStatus::Valid);

    now += std::chrono::seconds(3);
    for (int brightness = 0; brightness < 3; ++brightness)
    {
        cv::Mat mirrored;
        cv::flip(shaded(0.5, brightness), mirrored, 1);
        result = process(mirrored);
    }
    EXPECT_EQ(result.status, FaceRecognitionStatus::Valid);
    EXPECT_GT(result.similarity, 0.8F);
}
