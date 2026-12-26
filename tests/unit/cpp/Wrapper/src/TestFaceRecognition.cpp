#include "DataProcessor.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "Wrapper/support/ProcessorBackendFake.hpp"
#include "ufeel.h"

#include <array>
#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <utility>

namespace
{

struct TestProcessor
{
    std::unique_ptr<ProcessorBackendFake> ownedBackend = std::make_unique<ProcessorBackendFake>();
    ProcessorBackendFake* backend = ownedBackend.get();
    UFeelProcessor processor{std::move(ownedBackend)};
};

} // namespace

TEST(
    FaceRecognitionApiTest, RejectsMissingArguments
)
{
    TestProcessor test;
    UFeelFaceRecognitionResult result{};
    std::int32_t count = 0;

    EXPECT_EQ(ufeel_update_face_recognition(nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_get_face_recognition_result(nullptr, &result), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(result.status, UFEEL_FACE_RECOGNITION_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(
        ufeel_get_face_recognition_result(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(
        ufeel_update_face_recognition_from_frame(&test.processor, nullptr),
        UFEEL_STATUS_INVALID_FRAME
    );
    EXPECT_EQ(ufeel_get_people(&test.processor, nullptr, 2, &count), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(
        ufeel_get_people(&test.processor, nullptr, 0, nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_save_people(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_load_people(&test.processor, ""), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    FaceRecognitionApiTest, CopiesEveryField
)
{
    TestProcessor test;
    test.backend->faceRecognition = {
        .status = FaceRecognitionStatus::Valid,
        .personId = 7,
        .similarity = 0.75F,
        .rememberProgress = 0.5F,
        .face = {.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F},
    };
    UFeelFaceRecognitionResult result{};

    ASSERT_EQ(ufeel_get_face_recognition_result(&test.processor, &result), UFEEL_STATUS_OK);

    EXPECT_EQ(result.status, UFEEL_FACE_RECOGNITION_STATUS_VALID);
    EXPECT_EQ(result.personId, 7U);
    EXPECT_FLOAT_EQ(result.similarity, 0.75F);
    EXPECT_FLOAT_EQ(result.rememberProgress, 0.5F);
    EXPECT_FLOAT_EQ(result.face.x, 0.1F);
    EXPECT_FLOAT_EQ(result.face.y, 0.2F);
    EXPECT_FLOAT_EQ(result.face.width, 0.3F);
    EXPECT_FLOAT_EQ(result.face.height, 0.4F);
}

TEST(
    FaceRecognitionApiTest, MapsEveryStatus
)
{
    TestProcessor test;
    UFeelFaceRecognitionResult result{};
    std::array<std::pair<FaceRecognitionStatus, std::int32_t>, 5> const statuses{{
        {FaceRecognitionStatus::FaceUnavailable, UFEEL_FACE_RECOGNITION_STATUS_FACE_UNAVAILABLE},
        {FaceRecognitionStatus::Checking, UFEEL_FACE_RECOGNITION_STATUS_CHECKING},
        {FaceRecognitionStatus::Unknown, UFEEL_FACE_RECOGNITION_STATUS_UNKNOWN},
        {FaceRecognitionStatus::Remembering, UFEEL_FACE_RECOGNITION_STATUS_REMEMBERING},
        {FaceRecognitionStatus::FrameUnavailable, UFEEL_FACE_RECOGNITION_STATUS_FRAME_UNAVAILABLE},
    }};
    for (auto const& [status, expected] : statuses)
    {
        test.backend->faceRecognition = {.status = status};
        EXPECT_EQ(
            ufeel_get_face_recognition_result(&test.processor, &result),
            UFEEL_STATUS_NO_FACE_RECOGNITION
        );
        EXPECT_EQ(result.status, expected);
        EXPECT_EQ(ufeel_update_face_recognition(&test.processor), UFEEL_STATUS_NO_FACE_RECOGNITION);
    }

    test.backend->faceRecognitionStatus = DataProcessorStatus::CameraUnavailable;
    EXPECT_EQ(ufeel_update_face_recognition(&test.processor), UFEEL_STATUS_CAMERA_UNAVAILABLE);
}

TEST(
    FaceRecognitionApiTest, ManagesPeople
)
{
    TestProcessor test;
    std::int32_t count = 0;
    std::array<std::uint32_t, 1> ids{};

    EXPECT_EQ(ufeel_get_people(&test.processor, nullptr, 0, &count), UFEEL_STATUS_OK);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(ufeel_get_people(&test.processor, ids.data(), 1, &count), UFEEL_STATUS_OK);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(ids.at(0), 1U);

    EXPECT_EQ(ufeel_forget_person(&test.processor, 1), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_forget_person(&test.processor, 1), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_forget_everyone(&test.processor), UFEEL_STATUS_OK);
    EXPECT_TRUE(test.backend->people.empty());

    EXPECT_EQ(ufeel_begin_remembering_face(&test.processor), UFEEL_STATUS_OK);
    EXPECT_TRUE(test.backend->rememberingFace);
    EXPECT_EQ(ufeel_cancel_remembering_face(&test.processor), UFEEL_STATUS_OK);
    EXPECT_FALSE(test.backend->rememberingFace);

    EXPECT_EQ(ufeel_save_people(&test.processor, "people.txt"), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_load_people(&test.processor, "people.txt"), UFEEL_STATUS_OK);
    EXPECT_EQ(test.backend->peoplePath, "people.txt");
    test.backend->peopleFileWorks = false;
    EXPECT_EQ(ufeel_save_people(&test.processor, "people.txt"), UFEEL_STATUS_PEOPLE_FILE_FAILED);
    EXPECT_EQ(ufeel_load_people(&test.processor, "people.txt"), UFEEL_STATUS_PEOPLE_FILE_FAILED);
}

TEST(
    FaceRecognitionApiTest, ReportsAnUnsupportedBuild
)
{
    TestProcessor test;
    test.backend->unsupportedFeatures = FaceRecognition;
    UFeelFaceRecognitionResult result{};

    EXPECT_EQ(
        ufeel_get_face_recognition_result(&test.processor, &result),
        UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(result.status, UFEEL_FACE_RECOGNITION_STATUS_UNSUPPORTED_FEATURE);
    EXPECT_EQ(ufeel_begin_remembering_face(&test.processor), UFEEL_STATUS_UNSUPPORTED_FEATURE);
}

TEST(
    FaceRecognitionApiTest, AllocatesAndReleasesResults
)
{
    auto* result = ufeel_create_face_recognition_result();

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->status, 0);
    ufeel_free_face_recognition_result(result);
    EXPECT_NO_THROW(ufeel_free_face_recognition_result(nullptr));
}
