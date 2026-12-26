#ifndef UFEEL_TEXT_TEXT_HPP
#define UFEEL_TEXT_TEXT_HPP

#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"

#include <span>
#include <string>
#include <string_view>

namespace ufeel::text
{

[[nodiscard]] auto emotions(const EmotionResult& result) -> std::string;
[[nodiscard]] auto affect(const EmotionResult& result) -> std::string;
[[nodiscard]] auto dominantEmotion(const EmotionResult& result) -> std::string;
[[nodiscard]] auto speechToText(const SpeechToTextResult& result) -> std::string;
[[nodiscard]] auto defaultMicrophone(std::span<const Microphone> microphones) -> std::string;
[[nodiscard]] auto directions(const EyeTrackingResult& result) -> std::string;
[[nodiscard]] auto eyes(const EyeTrackingResult& result) -> std::string;
[[nodiscard]] auto eyeTracking(const EyeTrackingResult& result) -> std::string;
[[nodiscard]] auto heartRate(const HeartRateResult& result) -> std::string;
[[nodiscard]] auto handTracking(const HandTrackingResult& result) -> std::string;
[[nodiscard]] auto handGesture(HandGesture gesture) -> std::string_view;
/** How the player should move the hand, empty when it is well placed. */
[[nodiscard]] auto handPlacement(HandFeedback feedback) -> std::string_view;
[[nodiscard]] auto bodyTracking(const BodyTrackingResult& result) -> std::string;
/** How the player should move, empty when the body is well placed. */
[[nodiscard]] auto bodyPlacement(BodyFeedback feedback) -> std::string_view;
[[nodiscard]] auto faceRecognition(const FaceRecognitionResult& result) -> std::string;
[[nodiscard]] auto
eyeTrackingCalibrationFailure(const EyeTrackingCalibrationDiagnostics& diagnostics) -> std::string;
[[nodiscard]] auto eyeTrackingCalibrationFailure(EyeTrackingCalibrationFailureReason reason)
    -> std::string_view;
[[nodiscard]] auto emotionCalibrationFailure(const EmotionCalibrationDiagnostics& diagnostics)
    -> std::string;
[[nodiscard]] auto emotionCalibrationFailure(EmotionCalibrationFailureReason reason)
    -> std::string_view;
[[nodiscard]] auto emotionCalibrationTip(Emotion emotion) -> std::string;
[[nodiscard]] auto emotionCalibrationHint(Emotion emotion) -> std::string;

} // namespace ufeel::text

#endif // UFEEL_TEXT_TEXT_HPP
