#include "ufeel/Text/Text.hpp"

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

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace ufeel::text
{

namespace
{

auto fixed(
    float value, int precision
) -> std::string
{
    std::array<char, 64> buffer{};
    const auto [end, error] = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value, std::chars_format::fixed, precision
    );
    if (error != std::errc{})
    {
        return "?";
    }
    return {buffer.data(), end};
}

auto signedFixed(
    float value
) -> std::string
{
    const std::string magnitude = fixed(std::abs(value), 2);
    const bool negative = value < 0.0F && magnitude != fixed(0.0F, 2);
    return (negative ? "-" : "+") + magnitude;
}

auto join(
    std::span<const std::string> parts, std::string_view separator
) -> std::string
{
    std::string joined;
    for (const auto& part : parts)
    {
        if (!joined.empty())
        {
            joined.append(separator);
        }
        joined.append(part);
    }
    return joined;
}

auto emotionsUnavailable(
    EmotionStatus status
) -> std::string_view
{
    switch (status)
    {
    case EmotionStatus::FaceUnavailable:
        return "Face not detected";
    case EmotionStatus::NoEmotion:
        return "Face detected, no clear emotion";
    case EmotionStatus::FrameUnavailable:
        return "Camera frame unavailable";
    case EmotionStatus::UnsupportedFeature:
        return "Emotion detection is not built in";
    case EmotionStatus::Calibrating:
        return "Emotion calibration in progress";
    case EmotionStatus::Valid:
    case EmotionStatus::InvalidProcessor:
    case EmotionStatus::InternalError:
        break;
    }
    return "Emotion data unavailable";
}

auto eyeTrackingUnavailable(
    EyeTrackingStatus status
) -> std::string_view
{
    switch (status)
    {
    case EyeTrackingStatus::FaceUnavailable:
        return "Face not detected";
    case EyeTrackingStatus::LowQuality:
        return "Eye landmarks are low quality";
    case EyeTrackingStatus::Disabled:
        return "Eye tracking is disabled";
    case EyeTrackingStatus::FrameUnavailable:
        return "Camera frame unavailable";
    case EyeTrackingStatus::UnsupportedFeature:
        return "Eye tracking is not built in";
    case EyeTrackingStatus::NotCalibrated:
    case EyeTrackingStatus::Calibrating:
    case EyeTrackingStatus::Valid:
    case EyeTrackingStatus::InvalidProcessor:
    case EyeTrackingStatus::InternalError:
        break;
    }
    return "Eye tracking unavailable";
}

} // namespace

auto emotions(
    const EmotionResult& result
) -> std::string
{
    if (!result.isValid())
    {
        return std::string(emotionsUnavailable(result.status));
    }

    if (result.scores.empty())
    {
        return "No data";
    }

    std::vector<std::pair<std::string_view, float>> scores(
        result.scores.begin(), result.scores.end()
    );
    std::ranges::stable_sort(scores, std::ranges::greater{}, [](const auto& score) -> float {
        return score.second;
    });

    std::vector<std::string> lines;
    lines.reserve(scores.size());
    for (const auto& [label, score] : scores)
    {
        lines.push_back(std::string(label).append(": ").append(fixed(score, 3)));
    }
    return join(lines, "\n");
}

auto affect(
    const EmotionResult& result
) -> std::string
{
    if (!result.affect)
    {
        return "Valence and arousal unavailable";
    }
    return "Valence: " + fixed(result.affect->valence, 2) +
           "\nArousal: " + fixed(result.affect->arousal, 2);
}

auto dominantEmotion(
    const EmotionResult& result
) -> std::string
{
    const auto dominant = result.dominant();
    return dominant ? std::string(toString(*dominant)) : "None";
}

auto speechToText(
    const SpeechToTextResult& result
) -> std::string
{
    switch (result.status)
    {
    case SpeechToTextStatus::Disabled:
        return "Speech recognition is disabled";
    case SpeechToTextStatus::NoSpeech:
        return "No speech detected";
    case SpeechToTextStatus::Valid:
        return result.text;
    case SpeechToTextStatus::UnsupportedFeature:
        return "Speech recognition is not built in";
    case SpeechToTextStatus::InternalError:
        break;
    }
    return "Speech result unavailable";
}

auto defaultMicrophone(
    std::span<const Microphone> microphones
) -> std::string
{
    for (const Microphone& microphone : microphones)
    {
        if (microphone.isDefault)
        {
            return "Default microphone (" + microphone.name + ")";
        }
    }
    return "Default microphone";
}

auto directions(
    const EyeTrackingResult& result
) -> std::string
{
    if (!result.isTracked())
    {
        return std::string(eyeTrackingUnavailable(result.status));
    }

    if (result.areEyesClosed())
    {
        return "Eyes closed";
    }

    constexpr std::array<std::pair<EyeTrackingDirection, std::string_view>, 5> names{
        {
            {EyeTrackingDirection::Left, "left"},
            {EyeTrackingDirection::Right, "right"},
            {EyeTrackingDirection::Up, "up"},
            {EyeTrackingDirection::Down, "down"},
            {EyeTrackingDirection::Center, "center"},
        },
    };

    std::vector<std::string> parts;
    for (const auto& [direction, name] : names)
    {
        if (hasAny(result.directions, direction))
        {
            parts.emplace_back(name);
        }
    }

    return parts.empty() ? "No direction" : join(parts, ", ");
}

auto eyes(
    const EyeTrackingResult& result
) -> std::string
{
    if (!result.isTracked())
    {
        return {};
    }

    return "Gaze: (" + signedFixed(result.gazeX) + ", " + signedFixed(result.gazeY) +
           ")\nOpenness: L " + fixed(result.leftOpenness, 2) + " R " +
           fixed(result.rightOpenness, 2) + "\nBlinks: " + std::to_string(result.blinkCount);
}

auto eyeTracking(
    const EyeTrackingResult& result
) -> std::string
{
    if (!result.isValid())
    {
        return "Screen position unavailable";
    }

    return "Recorded: (" + fixed(result.recordedX, 3) + ", " + fixed(result.recordedY, 3) +
           ")\nEstimated: (" + fixed(result.estimatedX, 3) + ", " + fixed(result.estimatedY, 3) +
           ")\nConfidence: " + fixed(result.confidence * 100.0F, 0) + " %";
}

auto heartRate(
    const HeartRateResult& result
) -> std::string
{
    switch (result.status)
    {
    case HeartRateStatus::Valid:
        return std::to_string(result.bpm);
    case HeartRateStatus::JsonParseError:
        return "JSON parse error";
    case HeartRateStatus::JsonParseOutOfRange:
        return "JSON parse - out of range";
    case HeartRateStatus::RequestFailed:
        return "Request failed";
    case HeartRateStatus::NoData:
        return "No data";
    case HeartRateStatus::WrongPairingCode:
        return "Wrong pairing code";
    case HeartRateStatus::UnsupportedFeature:
        return "Heart rate is not built in";
    case HeartRateStatus::InternalError:
        break;
    }
    return "Heart rate unavailable";
}

auto handGesture(
    HandGesture gesture
) -> std::string_view
{
    switch (gesture)
    {
    case HandGesture::Fist:
        return "Fist";
    case HandGesture::OpenPalm:
        return "Open palm";
    case HandGesture::PointingUp:
        return "Pointing up";
    case HandGesture::ThumbDown:
        return "Thumb down";
    case HandGesture::ThumbUp:
        return "Thumb up";
    case HandGesture::Victory:
        return "Victory";
    case HandGesture::ILoveYou:
        return "I love you";
    case HandGesture::None:
        break;
    }
    return "No gesture";
}

auto handPlacement(
    HandFeedback feedback
) -> std::string_view
{
    if (hasAny(feedback, HandFeedback::TooClose))
    {
        return "Move back";
    }
    if (hasAny(feedback, HandFeedback::TooFar))
    {
        return "Come closer";
    }
    if (hasAny(feedback, HandFeedback::LeftEdge))
    {
        return "Move right";
    }
    if (hasAny(feedback, HandFeedback::RightEdge))
    {
        return "Move left";
    }
    if (hasAny(feedback, HandFeedback::TopEdge))
    {
        return "Move down";
    }
    if (hasAny(feedback, HandFeedback::BottomEdge))
    {
        return "Raise your hand";
    }
    return {};
}

auto handTracking(
    const HandTrackingResult& result
) -> std::string
{
    if (!result.isValid())
    {
        switch (result.status)
        {
        case HandTrackingStatus::HandUnavailable:
            return "No hand";
        case HandTrackingStatus::FrameUnavailable:
            return "Camera frame unavailable";
        case HandTrackingStatus::UnsupportedFeature:
            return "Hand tracking is not built in";
        case HandTrackingStatus::Valid:
        case HandTrackingStatus::InternalError:
        case HandTrackingStatus::InvalidProcessor:
            break;
        }
        return "Hand tracking unavailable";
    }

    std::vector<std::string> lines;
    for (const auto& hand : result.hands)
    {
        std::string line = hand.handedness == Handedness::Left ? "Left hand: " : "Right hand: ";
        line += handGesture(hand.gesture);
        if (hand.pinching)
        {
            line += ", pinching";
        }
        line += ", pointer (" + fixed(hand.pointerX, 2) + ", " + fixed(hand.pointerY, 2) + ")";
        const std::string_view advice = handPlacement(hand.feedback);
        if (!advice.empty())
        {
            line.append(", ").append(advice);
        }
        lines.push_back(std::move(line));
    }
    return join(lines, "\n");
}

auto bodyPlacement(
    BodyFeedback feedback
) -> std::string_view
{
    if (hasAny(feedback, BodyFeedback::TooClose | BodyFeedback::TopEdge | BodyFeedback::BottomEdge))
    {
        return "Step back";
    }
    if (hasAny(feedback, BodyFeedback::TooFar))
    {
        return "Come closer";
    }
    if (hasAny(feedback, BodyFeedback::LeftEdge))
    {
        return "Move right";
    }
    if (hasAny(feedback, BodyFeedback::RightEdge))
    {
        return "Move left";
    }
    return {};
}

auto bodyTracking(
    const BodyTrackingResult& result
) -> std::string
{
    switch (result.status)
    {
    case BodyTrackingStatus::Valid:
        break;
    case BodyTrackingStatus::BodyUnavailable:
        return "No body";
    case BodyTrackingStatus::FrameUnavailable:
        return "Camera frame unavailable";
    case BodyTrackingStatus::UnsupportedFeature:
        return "Body tracking is not built in";
    case BodyTrackingStatus::InternalError:
    case BodyTrackingStatus::InvalidProcessor:
        return "Body tracking unavailable";
    }

    const Body& body = result.body;
    std::string line = "Left arm " + fixed(body.leftArm.angle, 0) + " deg, right arm " +
                       fixed(body.rightArm.angle, 0) + " deg, lean " + fixed(body.lean, 0) + " deg";
    const std::string_view advice = bodyPlacement(body.feedback);
    if (!advice.empty())
    {
        line.append(", ").append(advice);
    }
    return line;
}

auto faceRecognition(
    const FaceRecognitionResult& result
) -> std::string
{
    switch (result.status)
    {
    case FaceRecognitionStatus::Valid:
        return "Person " + std::to_string(result.personId) + ", similarity " +
               fixed(result.similarity, 2);
    case FaceRecognitionStatus::Remembering:
        return "Remembering, " + fixed(result.rememberProgress * 100.0F, 0) + "%";
    case FaceRecognitionStatus::Checking:
        return "Checking the face";
    case FaceRecognitionStatus::Unknown:
        return "Nobody remembered";
    case FaceRecognitionStatus::FaceUnavailable:
        return "No face";
    case FaceRecognitionStatus::FrameUnavailable:
        return "Camera frame unavailable";
    case FaceRecognitionStatus::UnsupportedFeature:
        return "Face recognition is not built in";
    case FaceRecognitionStatus::InternalError:
    case FaceRecognitionStatus::InvalidProcessor:
        break;
    }
    return "Face recognition unavailable";
}

auto eyeTrackingCalibrationFailure(
    const EyeTrackingCalibrationDiagnostics& diagnostics
) -> std::string
{
    std::vector<std::string> lines{
        "Failure: " + std::string(eyeTrackingCalibrationFailure(diagnostics.failureReason)),
        "Valid targets: " + std::to_string(diagnostics.validTargetCount) + "/" +
            std::to_string(diagnostics.inputTargetCount),
        "Targets with enough raw samples: " +
            std::to_string(diagnostics.targetsWithEnoughRawSamples),
        "Targets with enough retained samples: " +
            std::to_string(diagnostics.targetsWithEnoughRetainedSamples),
    };

    if (diagnostics.invalidTargetCount > 0)
    {
        lines.push_back("Invalid targets: " + std::to_string(diagnostics.invalidTargetCount));
    }

    if (diagnostics.targetsWithInsufficientRawSamples > 0)
    {
        lines.push_back(
            "Targets with insufficient raw samples: " +
            std::to_string(diagnostics.targetsWithInsufficientRawSamples)
        );
    }

    if (diagnostics.targetsWithInsufficientRetainedSamples > 0)
    {
        lines.push_back(
            "Targets with insufficient retained samples: " +
            std::to_string(diagnostics.targetsWithInsufficientRetainedSamples)
        );
    }

    if (diagnostics.minimumRetainedSamples > 0 || diagnostics.maximumRetainedSamples > 0)
    {
        lines.push_back(
            "Retained samples per target: " + std::to_string(diagnostics.minimumRetainedSamples) +
            "-" + std::to_string(diagnostics.maximumRetainedSamples)
        );
    }

    lines.push_back(
        "Horizontal span: " + fixed(diagnostics.horizontalSpan, 3) +
        ", vertical span: " + fixed(diagnostics.verticalSpan, 3)
    );

    if (diagnostics.crossValidationTargetsEvaluated > 0)
    {
        lines.push_back(
            "Cross-validation targets evaluated: " +
            std::to_string(diagnostics.crossValidationTargetsEvaluated)
        );
        lines.push_back(
            "Mean cross-validation error: " + fixed(diagnostics.meanCrossValidationError, 3)
        );
        lines.push_back(
            "Maximum cross-validation error: " + fixed(diagnostics.maximumCrossValidationError, 3)
        );
    }

    if (diagnostics.regressionFailures > 0)
    {
        lines.push_back("Regression failures: " + std::to_string(diagnostics.regressionFailures));
    }

    if (diagnostics.meanErrorExceeded)
    {
        lines.emplace_back("The mean-error threshold was exceeded.");
    }

    if (diagnostics.maximumErrorExceeded)
    {
        lines.emplace_back("The maximum-error threshold was exceeded.");
    }

    return join(lines, "\n");
}

auto eyeTrackingCalibrationFailure(
    EyeTrackingCalibrationFailureReason reason
) -> std::string_view
{
    switch (reason)
    {
    case EyeTrackingCalibrationFailureReason::NotCalibrating:
        return "Eye-tracking calibration was not active. Start a new eye-tracking calibration.";
    case EyeTrackingCalibrationFailureReason::TooFewValidTargets:
        return "Not enough valid calibration targets were collected.";
    case EyeTrackingCalibrationFailureReason::InsufficientSamples:
        return "There were not enough usable samples. Keep your head steady and look directly at "
               "each target.";
    case EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage:
        return "The calibration targets did not cover enough of the screen horizontally.";
    case EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage:
        return "The calibration targets did not cover enough of the screen vertically.";
    case EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage:
        return "The targets were not distributed sufficiently across the screen.";
    case EyeTrackingCalibrationFailureReason::RegressionFailed:
        return "The calibration model could not be fitted. Repeat calibration.";
    case EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded:
        return "Average calibration error was too high. Repeat calibration while looking steadily "
               "at each target.";
    case EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded:
        return "At least one target had excessive prediction error. Repeat calibration and focus "
               "on each target.";
    case EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult:
        return "Calibration validation produced an invalid result. Repeat calibration.";
    case EyeTrackingCalibrationFailureReason::None:
        break;
    }
    return "Eye-tracking calibration failed without a specific failure reason.";
}

auto emotionCalibrationFailure(
    const EmotionCalibrationDiagnostics& diagnostics
) -> std::string
{
    std::vector<std::string> lines{
        "Failure: " + std::string(emotionCalibrationFailure(diagnostics.failureReason)),
        "Emotions with enough samples: " + std::to_string(diagnostics.targetsWithEnoughSamples) +
            "/" + std::to_string(diagnostics.targetCount),
    };

    if (diagnostics.minimumSamples > 0 || diagnostics.maximumSamples > 0)
    {
        lines.push_back(
            "Samples per emotion: " + std::to_string(diagnostics.minimumSamples) + "-" +
            std::to_string(diagnostics.maximumSamples)
        );
    }

    if (diagnostics.meanAccuracy > 0.0F)
    {
        lines.push_back("Mean accuracy: " + fixed(diagnostics.meanAccuracy, 2));
    }

    return join(lines, "\n");
}

auto emotionCalibrationFailure(
    EmotionCalibrationFailureReason reason
) -> std::string_view
{
    switch (reason)
    {
    case EmotionCalibrationFailureReason::NotCalibrating:
        return "Emotion calibration was not active. Start a new emotion calibration.";
    case EmotionCalibrationFailureReason::UnsupportedModel:
        return "This emotion model cannot be calibrated. Update the UFeel emotion model.";
    case EmotionCalibrationFailureReason::MissingEmotions:
        return "Some emotions were not recorded. Repeat emotion calibration.";
    case EmotionCalibrationFailureReason::InsufficientSamples:
        return "Your face was not visible long enough. Stay in front of the camera and repeat "
               "emotion calibration.";
    case EmotionCalibrationFailureReason::SolveFailed:
        return "The emotion calibration could not be fitted. Repeat emotion calibration.";
    case EmotionCalibrationFailureReason::IndistinctExpressions:
        return "The expressions were too similar to tell apart. Repeat emotion calibration with "
               "clearer expressions.";
    case EmotionCalibrationFailureReason::None:
        break;
    }
    return "Emotion calibration failed without a specific failure reason.";
}

auto emotionCalibrationTip(
    Emotion emotion
) -> std::string
{
    switch (emotion)
    {
    case Emotion::Angry:
        return "Look angry: lower and pull your eyebrows together, glare and press your lips";
    case Emotion::Disgusted:
        return "Look disgusted: wrinkle your nose and raise your upper lip";
    case Emotion::Fearful:
        return "Look fearful: raise and pull your eyebrows together, open your eyes wide and "
               "stretch your lips";
    case Emotion::Happy:
        return "Look happy: smile";
    case Emotion::Neutral:
        return "Look neutral: relax your face";
    case Emotion::Sad:
        return "Look sad: lower the corners of your mouth and raise the inner ends of your "
               "eyebrows";
    case Emotion::Surprised:
        return "Look surprised: raise your eyebrows, open your eyes and your mouth";
    }
    return "Act the emotion";
}

auto emotionCalibrationHint(
    Emotion emotion
) -> std::string
{
    return std::string(toString(emotion)) +
           " was hard to tell apart: recalibrate with a clearer expression";
}

} // namespace ufeel::text
