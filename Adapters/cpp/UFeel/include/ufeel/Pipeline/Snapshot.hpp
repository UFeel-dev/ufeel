#ifndef UFEEL_PIPELINE_SNAPSHOT_HPP
#define UFEEL_PIPELINE_SNAPSHOT_HPP

#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Pipeline/Clock.hpp"

#include <cstdint>
#include <string>

namespace ufeel
{

/** capturedAt is the frame capture time, or the reading time for features without frames. It is the
 * clock epoch until the feature gives a result. */
struct FeatureTiming
{
    Clock::time_point capturedAt;
    Clock::duration processingTime{};
};

struct Snapshot
{
    std::uint64_t sequence = 0;
    bool frameAvailable = false;
    Status frameStatus = Status::InvalidFrame;
    std::string message;
    EmotionResult emotions;
    EyeTrackingResult eyeTracking;
    SpeechToTextResult speechToText;
    HeartRateResult heartRate;
    HandTrackingResult handTracking;
    BodyTrackingResult bodyTracking;
    FaceRecognitionResult faceRecognition;
    FeatureTiming emotionsTiming;
    FeatureTiming eyeTrackingTiming;
    FeatureTiming speechToTextTiming;
    FeatureTiming heartRateTiming;
    FeatureTiming handTrackingTiming;
    FeatureTiming bodyTrackingTiming;
    FeatureTiming faceRecognitionTiming;
};

} // namespace ufeel

#endif // UFEEL_PIPELINE_SNAPSHOT_HPP
