#ifndef UFEEL_UFEEL_HPP
#define UFEEL_UFEEL_HPP

#include "ufeel/Calibration/CalibrationOutcome.hpp"                   // IWYU pragma: export
#include "ufeel/Calibration/EmotionCalibration.hpp"                   // IWYU pragma: export
#include "ufeel/Calibration/EmotionCalibrationPresenter.hpp"          // IWYU pragma: export
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"             // IWYU pragma: export
#include "ufeel/Calibration/EyeTrackingCalibration.hpp"               // IWYU pragma: export
#include "ufeel/Calibration/EyeTrackingCalibrationPresenter.hpp"      // IWYU pragma: export
#include "ufeel/Calibration/EyeTrackingCalibrationResult.hpp"         // IWYU pragma: export
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"     // IWYU pragma: export
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp" // IWYU pragma: export
#include "ufeel/Configuration/PackageLayout.hpp"                      // IWYU pragma: export
#include "ufeel/Configuration/PeopleStore.hpp"                        // IWYU pragma: export
#include "ufeel/Configuration/ProfileStorage.hpp"                     // IWYU pragma: export
#include "ufeel/Model/BodyTrackingResult.hpp"                         // IWYU pragma: export
#include "ufeel/Model/Camera.hpp"                                     // IWYU pragma: export
#include "ufeel/Model/Detection.hpp"                                  // IWYU pragma: export
#include "ufeel/Model/EmotionCalibration.hpp"                         // IWYU pragma: export
#include "ufeel/Model/EmotionResult.hpp"                              // IWYU pragma: export
#include "ufeel/Model/EyeTrackingCalibration.hpp"                     // IWYU pragma: export
#include "ufeel/Model/EyeTrackingResult.hpp"                          // IWYU pragma: export
#include "ufeel/Model/FaceRecognitionResult.hpp"                      // IWYU pragma: export
#include "ufeel/Model/Flags.hpp"                                      // IWYU pragma: export
#include "ufeel/Model/Frame.hpp"                                      // IWYU pragma: export
#include "ufeel/Model/FrameSource.hpp"                                // IWYU pragma: export
#include "ufeel/Model/HandTrackingResult.hpp"                         // IWYU pragma: export
#include "ufeel/Model/HeartRateResult.hpp"                            // IWYU pragma: export
#include "ufeel/Model/Microphone.hpp"                                 // IWYU pragma: export
#include "ufeel/Model/SpeechToTextResult.hpp"                         // IWYU pragma: export
#include "ufeel/Model/Status.hpp"                                     // IWYU pragma: export
#include "ufeel/Native/Error.hpp"                                     // IWYU pragma: export
#include "ufeel/Native/Log.hpp"                                       // IWYU pragma: export
#include "ufeel/Native/Processor.hpp"                                 // IWYU pragma: export
#include "ufeel/Native/Version.hpp"                                   // IWYU pragma: export
#include "ufeel/Pipeline/Clock.hpp"                                   // IWYU pragma: export
#include "ufeel/Pipeline/EyeTrackingSmoother.hpp"                     // IWYU pragma: export
#include "ufeel/Pipeline/FeatureDemand.hpp"                           // IWYU pragma: export
#include "ufeel/Pipeline/FeatureScheduler.hpp"                        // IWYU pragma: export
#include "ufeel/Pipeline/LatestFrameCapture.hpp"                      // IWYU pragma: export
#include "ufeel/Pipeline/Session.hpp"                                 // IWYU pragma: export
#include "ufeel/Pipeline/Snapshot.hpp"                                // IWYU pragma: export
#include "ufeel/Rules/RuleSet.hpp"                                    // IWYU pragma: export
#include "ufeel/Text/Text.hpp"                                        // IWYU pragma: export

#endif // UFEEL_UFEEL_HPP
