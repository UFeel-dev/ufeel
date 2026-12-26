add_executable(
    run_library_unit_tests

    $<$<PLATFORM_ID:Linux>:Utils/TestCameraList.cpp>
    $<$<PLATFORM_ID:Windows>:Utils/TestCameraListWindows.cpp>
    Utils/TestCameraReader.cpp
    Utils/TestFrameChecker.cpp
    Utils/TestFrameFormat.cpp
    Utils/TestLog.cpp
    Utils/TestProfileFile.cpp
    Utils/TestUtf8Path.cpp
    $<$<PLATFORM_ID:Linux>:../support/NoSystemServices.cpp>
)

if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_EYE_TRACKING OR UFEEL_ENABLE_HAND_TRACKING OR
   UFEEL_ENABLE_BODY_TRACKING OR UFEEL_ENABLE_FACE_RECOGNITION)
    target_sources(run_library_unit_tests PRIVATE Utils/TestVideoFileReader.cpp)
endif()

if(NOT UFEEL_ENABLE_EMOTIONS AND NOT UFEEL_ENABLE_EYE_TRACKING AND
   NOT UFEEL_ENABLE_SPEECH_TO_TEXT AND NOT UFEEL_ENABLE_HEART_RATE AND
   NOT UFEEL_ENABLE_HAND_TRACKING AND NOT UFEEL_ENABLE_BODY_TRACKING AND
   NOT UFEEL_ENABLE_FACE_RECOGNITION)
    target_sources(run_library_unit_tests PRIVATE TestFeatureSelection.cpp)
endif()

if(UFEEL_ENABLE_EMOTIONS AND UFEEL_ENABLE_EYE_TRACKING AND
   UFEEL_ENABLE_SPEECH_TO_TEXT AND UFEEL_ENABLE_HEART_RATE AND UFEEL_ENABLE_HAND_TRACKING AND
   UFEEL_ENABLE_BODY_TRACKING AND UFEEL_ENABLE_FACE_RECOGNITION)
    target_sources(run_library_unit_tests PRIVATE TestDataProcessor.cpp)
endif()

if(UFEEL_ENABLE_EMOTIONS)
    target_sources(run_library_unit_tests PRIVATE
        Emotions/TestEmotionCalibrationModel.cpp
        Emotions/TestEmotionDetector.cpp
        Emotions/TestEmotionModelSpec.cpp
        Emotions/TestEmotionResult.cpp
        Emotions/Inference/TestAffectTracker.cpp
        Emotions/Inference/TestEmotionTracker.cpp
        Emotions/Inference/TestFaceCrop.cpp
        Emotions/Inference/TestFaceDetector.cpp
        Emotions/Inference/TestInferencePipeline.cpp
    )
endif()

if(UFEEL_ENABLE_EYE_TRACKING)
    target_sources(run_library_unit_tests PRIVATE
        EyeTracking/IrisDetection/TestDetectionPostProcess.cpp
        EyeTracking/IrisDetection/TestFaceDetection.cpp
        EyeTracking/IrisDetection/TestFaceLandmark.cpp
        EyeTracking/IrisDetection/TestIrisLandmark.cpp
        EyeTracking/TestEyeAnatomy.cpp
        EyeTracking/TestEyeBlinkTracker.cpp
        EyeTracking/TestEyeGazeDirection.cpp
        EyeTracking/TestEyeTrackingCalibrationModel.cpp
        EyeTracking/TestEyeTrackingDetector.cpp
        EyeTracking/TestEyeTrackingDriftCorrection.cpp
        EyeTracking/TestEyeTrackingFilter.cpp
        EyeTracking/TestEyeTrackingGeometry.cpp
    )
endif()

if(UFEEL_ENABLE_EYE_TRACKING OR UFEEL_ENABLE_HAND_TRACKING OR
   UFEEL_ENABLE_BODY_TRACKING)
    target_sources(run_library_unit_tests PRIVATE
        Inference/TestCropRegion.cpp
        Inference/TestModelLoader.cpp
        Inference/TestOneEuroFilter.cpp
    )
endif()

if(UFEEL_ENABLE_HAND_TRACKING)
    target_sources(run_library_unit_tests PRIVATE
        HandTracking/TestHandFingers.cpp
        HandTracking/TestHandInteraction.cpp
        HandTracking/TestHandModels.cpp
        HandTracking/TestHandRegion.cpp
        HandTracking/TestHandSmoother.cpp
        HandTracking/TestHandTrackingDetector.cpp
        HandTracking/TestPalmDetection.cpp
    )
endif()

if(UFEEL_ENABLE_BODY_TRACKING)
    target_sources(run_library_unit_tests PRIVATE
        BodyTracking/TestBodyModels.cpp
        BodyTracking/TestBodyPose.cpp
        BodyTracking/TestBodyTrackingDetector.cpp
    )
endif()

if(UFEEL_ENABLE_FACE_RECOGNITION)
    target_sources(run_library_unit_tests PRIVATE
        FaceRecognition/TestFaceRecognitionDetector.cpp
        FaceRecognition/TestKnownPeople.cpp
    )
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    target_sources(run_library_unit_tests PRIVATE
        SpeechToText/TestAudioCapture.cpp
        SpeechToText/TestSpeechRecognizer.cpp
        SpeechToText/TestSpeechToTextDetector.cpp
        $<$<PLATFORM_ID:Linux>:SpeechToText/TestPulseSources.cpp>
    )
endif()

if(UFEEL_ENABLE_HEART_RATE)
    target_sources(run_library_unit_tests PRIVATE
        HeartRate/TestHeartRateDetector.cpp
        HeartRate/TestHeartRateMeasurement.cpp
        HeartRate/TestHeartRateSource.cpp
        HeartRate/TestSensorHeartRateSource.cpp
        HeartRate/TestWatchHeartRateSource.cpp
        $<$<PLATFORM_ID:Linux>:HeartRate/TestBleHeartRateSource.cpp>
    )
    target_link_libraries(run_library_unit_tests PRIVATE $<$<PLATFORM_ID:Linux>:ufeel_dbus>)
endif()

target_link_libraries(
    run_library_unit_tests
    PRIVATE
        GTest::gtest_main
        ufeel_detection_library
)

if(TFLITE_LINK_LIBRARIES)
    target_link_libraries(run_library_unit_tests PRIVATE ${TFLITE_LINK_LIBRARIES})
endif()

target_include_directories(run_library_unit_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    ${TFLITE_DIR}/include
)

target_compile_definitions(run_library_unit_tests PRIVATE
    DATA_PROCESSOR_MODEL_DIR_PATH="${CMAKE_SOURCE_DIR}/models"
    EMOTIONS_MODEL_DIR_PATH="${CMAKE_SOURCE_DIR}/models"
    MODEL_LOADER_TEST_MODEL_PATH="${CMAKE_SOURCE_DIR}/models/EyeTracking/face_detection_short.tflite"
    MODEL_DIR_PATH="${CMAKE_SOURCE_DIR}/models/EyeTracking"
    RESOURCES_DIR_PATH="${CMAKE_SOURCE_DIR}/tests/resources"
)

include(GoogleTest)

gtest_discover_tests(
    run_library_unit_tests
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    PROPERTIES LABELS unit
    DISCOVERY_MODE PRE_TEST
)

if(UFEEL_ENABLE_COVERAGE)
    target_compile_options(run_library_unit_tests PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_link_options(run_library_unit_tests PRIVATE ${COVERAGE_LINK_OPTIONS})
endif()
