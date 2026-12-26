#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Text/Text.hpp"

#include <gtest/gtest.h>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace
{

auto trackedEyes() -> ufeel::EyeTrackingResult
{
    return {
        .status = ufeel::EyeTrackingStatus::NotCalibrated,
        .directions = ufeel::EyeTrackingDirection::Left | ufeel::EyeTrackingDirection::Up,
        .gazeX = -0.004F,
        .gazeY = 0.25F,
        .leftOpenness = 0.9F,
        .rightOpenness = 0.85F,
        .eyeState = ufeel::EyeState::Tracked,
        .blinkCount = 3,
    };
}

} // namespace

TEST(
    TextTest, ListsEmotionsByScore
)
{
    const ufeel::EmotionResult result{
        .status = ufeel::EmotionStatus::Valid,
        .scores = {{"angry", 0.1F}, {"happy", 0.75F}, {"sad", 0.1F}},
    };

    EXPECT_EQ(ufeel::text::emotions(result), "happy: 0.750\nangry: 0.100\nsad: 0.100");
    EXPECT_EQ(ufeel::text::dominantEmotion(result), "Happy");
}

TEST(
    TextTest, ListsValenceAndArousal
)
{
    EXPECT_EQ(ufeel::text::affect({}), "Valence and arousal unavailable");
    EXPECT_EQ(
        ufeel::text::affect({.affect = ufeel::Affect{.valence = -0.4F, .arousal = 0.75F}}),
        "Valence: -0.40\nArousal: 0.75"
    );
}

TEST(
    TextTest, DescribesUnavailableEmotions
)
{
    EXPECT_EQ(
        ufeel::text::emotions({.status = ufeel::EmotionStatus::FaceUnavailable, .scores = {}}),
        "Face not detected"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = ufeel::EmotionStatus::NoEmotion, .scores = {}}),
        "Face detected, no clear emotion"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = ufeel::EmotionStatus::Calibrating, .scores = {}}),
        "Emotion calibration in progress"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = ufeel::EmotionStatus::InternalError, .scores = {}}),
        "Emotion data unavailable"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = ufeel::EmotionStatus::Valid, .scores = {}}), "No data"
    );
    EXPECT_EQ(ufeel::text::dominantEmotion({}), "None");
}

TEST(
    TextTest, DescribesSpeech
)
{
    EXPECT_EQ(ufeel::text::speechToText({}), "Speech recognition is disabled");
    EXPECT_EQ(
        ufeel::text::speechToText({.status = ufeel::SpeechToTextStatus::NoSpeech, .text = {}}),
        "No speech detected"
    );
    EXPECT_EQ(
        ufeel::text::speechToText({.status = ufeel::SpeechToTextStatus::Valid, .text = "bonjour"}),
        "bonjour"
    );
    EXPECT_EQ(
        ufeel::text::speechToText(
            {.status = ufeel::SpeechToTextStatus::UnsupportedFeature, .text = {}}
        ),
        "Speech recognition is not built in"
    );
}

TEST(
    TextTest, NamesTheDefaultMicrophone
)
{
    const std::vector<ufeel::Microphone> microphones{
        {.id = "a", .name = "Built-in"},
        {.id = "b", .name = "Headset", .isDefault = true},
    };

    EXPECT_EQ(ufeel::text::defaultMicrophone(microphones), "Default microphone (Headset)");
    EXPECT_EQ(ufeel::text::defaultMicrophone({}), "Default microphone");
}

TEST(
    TextTest, DescribesGazeDirections
)
{
    ufeel::EyeTrackingResult closed = trackedEyes();
    closed.eyeState = closed.eyeState | ufeel::EyeState::LeftClosed | ufeel::EyeState::RightClosed;
    ufeel::EyeTrackingResult still = trackedEyes();
    still.directions = ufeel::EyeTrackingDirection::None;

    EXPECT_EQ(ufeel::text::directions(trackedEyes()), "left, up");
    EXPECT_EQ(ufeel::text::directions(closed), "Eyes closed");
    EXPECT_EQ(ufeel::text::directions(still), "No direction");
    EXPECT_EQ(
        ufeel::text::directions({.status = ufeel::EyeTrackingStatus::LowQuality}),
        "Eye landmarks are low quality"
    );
    EXPECT_EQ(
        ufeel::text::directions({.status = ufeel::EyeTrackingStatus::UnsupportedFeature}),
        "Eye tracking is not built in"
    );
    EXPECT_EQ(ufeel::text::directions({}), "Camera frame unavailable");
}

TEST(
    TextTest, DescribesTrackedEyes
)
{
    EXPECT_EQ(
        ufeel::text::eyes(trackedEyes()), "Gaze: (+0.00, +0.25)\nOpenness: L 0.90 R 0.85\nBlinks: 3"
    );
    EXPECT_EQ(ufeel::text::eyes({}), "");
}

TEST(
    TextTest, DescribesScreenPositions
)
{
    const ufeel::EyeTrackingResult valid{
        .status = ufeel::EyeTrackingStatus::Valid,
        .estimatedX = 0.5F,
        .estimatedY = 0.25F,
        .recordedX = 0.125F,
        .recordedY = 1.0F,
        .confidence = 0.876F,
    };

    EXPECT_EQ(
        ufeel::text::eyeTracking(valid),
        "Recorded: (0.125, 1.000)\nEstimated: (0.500, 0.250)\nConfidence: 88 %"
    );
    EXPECT_EQ(ufeel::text::eyeTracking({}), "Screen position unavailable");
}

TEST(
    TextTest, DescribesTheBody
)
{
    using ufeel::BodyFeedback;
    using ufeel::BodyTrackingStatus;

    ufeel::Body body{.lean = -2.0F, .leftArm = {.angle = 90.0F}, .rightArm = {.angle = 45.0F}};
    EXPECT_EQ(
        ufeel::text::bodyTracking({.status = BodyTrackingStatus::Valid, .body = body}),
        "Left arm 90 deg, right arm 45 deg, lean -2 deg"
    );
    body.feedback = BodyFeedback::TooFar | BodyFeedback::LeftEdge;
    EXPECT_EQ(
        ufeel::text::bodyTracking({.status = BodyTrackingStatus::Valid, .body = body}),
        "Left arm 90 deg, right arm 45 deg, lean -2 deg, Come closer"
    );
    EXPECT_EQ(
        ufeel::text::bodyTracking({.status = BodyTrackingStatus::BodyUnavailable, .body = {}}),
        "No body"
    );
    EXPECT_EQ(ufeel::text::bodyTracking({}), "Camera frame unavailable");
    EXPECT_EQ(
        ufeel::text::bodyTracking({.status = BodyTrackingStatus::UnsupportedFeature, .body = {}}),
        "Body tracking is not built in"
    );
    EXPECT_EQ(
        ufeel::text::bodyTracking({.status = BodyTrackingStatus::InternalError, .body = {}}),
        "Body tracking unavailable"
    );
    EXPECT_EQ(ufeel::text::bodyPlacement(BodyFeedback::BottomEdge), "Step back");
    EXPECT_EQ(ufeel::text::bodyPlacement(BodyFeedback::LeftEdge), "Move right");
    EXPECT_EQ(ufeel::text::bodyPlacement(BodyFeedback::RightEdge), "Move left");
    EXPECT_TRUE(ufeel::text::bodyPlacement(BodyFeedback::None).empty());
}

TEST(
    TextTest, DescribesTheRecognizedPerson
)
{
    using ufeel::FaceRecognitionStatus;
    using ufeel::text::faceRecognition;

    EXPECT_EQ(
        faceRecognition(
            {.status = FaceRecognitionStatus::Valid, .personId = 2, .similarity = 0.756F}
        ),
        "Person 2, similarity 0.76"
    );
    EXPECT_EQ(
        faceRecognition({.status = FaceRecognitionStatus::Remembering, .rememberProgress = 0.4F}),
        "Remembering, 40%"
    );
    EXPECT_EQ(faceRecognition({.status = FaceRecognitionStatus::Checking}), "Checking the face");
    EXPECT_EQ(faceRecognition({.status = FaceRecognitionStatus::Unknown}), "Nobody remembered");
    EXPECT_EQ(faceRecognition({.status = FaceRecognitionStatus::FaceUnavailable}), "No face");
    EXPECT_EQ(faceRecognition({}), "Camera frame unavailable");
    EXPECT_EQ(
        faceRecognition({.status = FaceRecognitionStatus::UnsupportedFeature}),
        "Face recognition is not built in"
    );
    EXPECT_EQ(
        faceRecognition({.status = FaceRecognitionStatus::InternalError}),
        "Face recognition unavailable"
    );
}

TEST(
    TextTest, DescribesHands
)
{
    using ufeel::HandFeedback;
    using ufeel::HandTrackingStatus;

    ufeel::Hand left{.handedness = ufeel::Handedness::Left, .pointerX = 0.25F, .pointerY = 0.5F};
    left.gesture = ufeel::HandGesture::OpenPalm;
    ufeel::Hand right{.handedness = ufeel::Handedness::Right, .pinching = true};
    right.feedback = HandFeedback::TooFar | HandFeedback::LeftEdge;

    EXPECT_EQ(
        ufeel::text::handTracking({.status = HandTrackingStatus::Valid, .hands = {left, right}}),
        "Left hand: Open palm, pointer (0.25, 0.50)\nRight hand: No gesture, pinching, pointer "
        "(0.50, 0.50), Come closer"
    );
    EXPECT_EQ(
        ufeel::text::handTracking({.status = HandTrackingStatus::HandUnavailable, .hands = {}}),
        "No hand"
    );
    EXPECT_EQ(ufeel::text::handTracking({}), "Camera frame unavailable");
    EXPECT_EQ(
        ufeel::text::handTracking({.status = HandTrackingStatus::UnsupportedFeature, .hands = {}}),
        "Hand tracking is not built in"
    );
    EXPECT_EQ(
        ufeel::text::handTracking({.status = HandTrackingStatus::InternalError, .hands = {}}),
        "Hand tracking unavailable"
    );
    EXPECT_EQ(ufeel::text::handPlacement(HandFeedback::TooClose), "Move back");
    EXPECT_EQ(ufeel::text::handPlacement(HandFeedback::RightEdge), "Move left");
    EXPECT_EQ(ufeel::text::handPlacement(HandFeedback::TopEdge), "Move down");
    EXPECT_EQ(ufeel::text::handPlacement(HandFeedback::BottomEdge), "Raise your hand");
    EXPECT_TRUE(ufeel::text::handPlacement(HandFeedback::None).empty());
    EXPECT_EQ(ufeel::text::handGesture(ufeel::HandGesture::Fist), "Fist");
    EXPECT_EQ(ufeel::text::handGesture(ufeel::HandGesture::ILoveYou), "I love you");
}

TEST(
    TextTest, DescribesHeartRates
)
{
    EXPECT_EQ(ufeel::text::heartRate({.status = ufeel::HeartRateStatus::Valid, .bpm = 72}), "72");
    EXPECT_EQ(
        ufeel::text::heartRate({.status = ufeel::HeartRateStatus::RequestFailed}), "Request failed"
    );
    EXPECT_EQ(ufeel::text::heartRate({}), "No data");
    EXPECT_EQ(
        ufeel::text::heartRate({.status = ufeel::HeartRateStatus::UnsupportedFeature}),
        "Heart rate is not built in"
    );
}

TEST(
    TextTest, DescribesEyeTrackingCalibrationFailures
)
{
    const ufeel::EyeTrackingCalibrationDiagnostics diagnostics{
        .failureReason = ufeel::EyeTrackingCalibrationFailureReason::TooFewValidTargets,
        .inputTargetCount = 9,
        .targetsWithEnoughRawSamples = 7,
        .targetsWithEnoughRetainedSamples = 6,
        .validTargetCount = 5,
        .minimumRetainedSamples = 3,
        .maximumRetainedSamples = 12,
        .horizontalSpan = 0.5F,
        .verticalSpan = 0.25F,
        .meanErrorExceeded = true,
    };

    EXPECT_EQ(
        ufeel::text::eyeTrackingCalibrationFailure(diagnostics),
        "Failure: Not enough valid calibration targets were collected.\n"
        "Valid targets: 5/9\n"
        "Targets with enough raw samples: 7\n"
        "Targets with enough retained samples: 6\n"
        "Retained samples per target: 3-12\n"
        "Horizontal span: 0.500, vertical span: 0.250\n"
        "The mean-error threshold was exceeded."
    );
    EXPECT_EQ(
        ufeel::text::eyeTrackingCalibrationFailure(
            ufeel::EyeTrackingCalibrationFailureReason::None
        ),
        "Eye-tracking calibration failed without a specific failure reason."
    );
}

TEST(
    TextTest, DescribesEmotionCalibrationFailures
)
{
    const ufeel::EmotionCalibrationDiagnostics diagnostics{
        .failureReason = ufeel::EmotionCalibrationFailureReason::IndistinctExpressions,
        .targetCount = 7,
        .targetsWithEnoughSamples = 7,
        .minimumSamples = 21,
        .maximumSamples = 56,
        .meanAccuracy = 0.42F,
    };

    EXPECT_EQ(
        ufeel::text::emotionCalibrationFailure(diagnostics),
        "Failure: The expressions were too similar to tell apart. Repeat emotion calibration with "
        "clearer expressions.\n"
        "Emotions with enough samples: 7/7\n"
        "Samples per emotion: 21-56\n"
        "Mean accuracy: 0.42"
    );
    EXPECT_EQ(
        ufeel::text::emotionCalibrationFailure(ufeel::EmotionCalibrationFailureReason::None),
        "Emotion calibration failed without a specific failure reason."
    );
}

TEST(
    TextTest, GuidesEachCalibratedEmotion
)
{
    EXPECT_EQ(ufeel::text::emotionCalibrationTip(ufeel::Emotion::Happy), "Look happy: smile");
    EXPECT_TRUE(
        ufeel::text::emotionCalibrationTip(ufeel::Emotion::Fearful).starts_with("Look fearful:")
    );
    EXPECT_EQ(
        ufeel::text::emotionCalibrationHint(ufeel::Emotion::Sad),
        "Sad was hard to tell apart: recalibrate with a clearer expression"
    );
}

TEST(
    TextTest, DescribesEveryUnavailableStatus
)
{
    using ufeel::EmotionStatus;
    using ufeel::EyeTrackingStatus;
    using ufeel::HeartRateStatus;
    using ufeel::SpeechToTextStatus;

    EXPECT_EQ(
        ufeel::text::emotions({.status = EmotionStatus::FrameUnavailable, .scores = {}}),
        "Camera frame unavailable"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = EmotionStatus::UnsupportedFeature, .scores = {}}),
        "Emotion detection is not built in"
    );
    EXPECT_EQ(
        ufeel::text::emotions({.status = EmotionStatus::InvalidProcessor, .scores = {}}),
        "Emotion data unavailable"
    );
    EXPECT_EQ(ufeel::text::emotions({.status = EmotionStatus::Valid, .scores = {}}), "No data");

    EXPECT_EQ(
        ufeel::text::directions({.status = EyeTrackingStatus::FaceUnavailable}), "Face not detected"
    );
    EXPECT_EQ(
        ufeel::text::directions({.status = EyeTrackingStatus::Disabled}), "Eye tracking is disabled"
    );
    for (const auto status :
         {EyeTrackingStatus::NotCalibrated,
          EyeTrackingStatus::Calibrating,
          EyeTrackingStatus::Valid,
          EyeTrackingStatus::InvalidProcessor,
          EyeTrackingStatus::InternalError})
    {
        EXPECT_EQ(ufeel::text::directions({.status = status}), "Eye tracking unavailable");
    }

    EXPECT_EQ(
        ufeel::text::speechToText({.status = SpeechToTextStatus::InternalError}),
        "Speech result unavailable"
    );
    EXPECT_EQ(
        ufeel::text::heartRate({.status = HeartRateStatus::JsonParseError}), "JSON parse error"
    );
    EXPECT_EQ(
        ufeel::text::heartRate({.status = HeartRateStatus::JsonParseOutOfRange}),
        "JSON parse - out of range"
    );
    EXPECT_EQ(
        ufeel::text::heartRate({.status = HeartRateStatus::InternalError}), "Heart rate unavailable"
    );
}

TEST(
    TextTest, ExplainsEveryCalibrationFailureDistinctly
)
{
    const std::string_view eyeFallback = ufeel::text::eyeTrackingCalibrationFailure(
        ufeel::EyeTrackingCalibrationFailureReason::None
    );
    std::set<std::string_view> eyeReasons;
    for (auto reason = static_cast<int>(ufeel::EyeTrackingCalibrationFailureReason::NotCalibrating);
         reason <=
         static_cast<int>(ufeel::EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult);
         ++reason)
    {
        eyeReasons.insert(
            ufeel::text::eyeTrackingCalibrationFailure(
                static_cast<ufeel::EyeTrackingCalibrationFailureReason>(reason)
            )
        );
    }
    EXPECT_EQ(eyeReasons.size(), 10U);
    EXPECT_FALSE(eyeReasons.contains(eyeFallback));

    const std::string_view emotionFallback =
        ufeel::text::emotionCalibrationFailure(ufeel::EmotionCalibrationFailureReason::None);
    std::set<std::string_view> emotionReasons;
    for (auto reason = static_cast<int>(ufeel::EmotionCalibrationFailureReason::NotCalibrating);
         reason <= static_cast<int>(ufeel::EmotionCalibrationFailureReason::IndistinctExpressions);
         ++reason)
    {
        emotionReasons.insert(
            ufeel::text::emotionCalibrationFailure(
                static_cast<ufeel::EmotionCalibrationFailureReason>(reason)
            )
        );
    }
    EXPECT_EQ(emotionReasons.size(), 6U);
    EXPECT_FALSE(emotionReasons.contains(emotionFallback));
}

TEST(
    TextTest, ListsBothExceededCrossValidationThresholds
)
{
    const auto text = ufeel::text::eyeTrackingCalibrationFailure(
        ufeel::EyeTrackingCalibrationDiagnostics{
            .failureReason =
                ufeel::EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded,
            .meanErrorExceeded = true,
            .maximumErrorExceeded = true,
        }
    );

    EXPECT_NE(text.find("The mean-error threshold was exceeded."), std::string::npos);
    EXPECT_NE(text.find("The maximum-error threshold was exceeded."), std::string::npos);
}

TEST(
    TextTest, FallsBackForAnUnknownEmotion
)
{
    EXPECT_EQ(
        ufeel::text::emotionCalibrationTip(static_cast<ufeel::Emotion>(99)), "Act the emotion"
    );
}
