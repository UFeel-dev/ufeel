add_executable(
    run_wrapper_unit_tests

    src/TestLogging.cpp
    src/TestWrapperBehavior.cpp

    internal/TestErrorHandling.cpp
    internal/TestFrameConversion.cpp
    internal/TestMemory.cpp
)

if(UFEEL_ENABLE_EMOTIONS AND UFEEL_ENABLE_EYE_TRACKING AND
   UFEEL_ENABLE_SPEECH_TO_TEXT AND UFEEL_ENABLE_HEART_RATE AND UFEEL_ENABLE_HAND_TRACKING AND
   UFEEL_ENABLE_BODY_TRACKING AND UFEEL_ENABLE_FACE_RECOGNITION)
    target_sources(run_wrapper_unit_tests PRIVATE
        src/TestEmotions.cpp
        src/TestEyeTracking.cpp
        src/TestHandTracking.cpp
        src/TestBodyTracking.cpp
        src/TestFaceRecognition.cpp
        src/TestHeartRate.cpp
        src/TestSpeechToText.cpp
    )
endif()

target_include_directories(run_wrapper_unit_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../include"
    "${WRAPPER_DIR}/include"
    "${WRAPPER_DIR}/src/include"
    "${LIBRARY_DIR}/include"
)

target_include_directories(run_wrapper_unit_tests SYSTEM PRIVATE
    "${OPENCV_DIR}/include/opencv4"
    "${TFLITE_DIR}/include"
)

target_compile_definitions(run_wrapper_unit_tests PRIVATE
    UFEEL_TEST_MODEL_DIR="${CMAKE_SOURCE_DIR}/models"
    UFEEL_TEST_SPEECH_MODEL_DIR="${CMAKE_SOURCE_DIR}/models/SpeechToText/vosk-model-small-en-us-0.15"
)

target_link_libraries(
    run_wrapper_unit_tests
    PRIVATE
        GTest::gtest_main
        ufeel_wrapper
        ufeel_feature_flags
        ufeel_log
        opencv_core
)

include(GoogleTest)

gtest_discover_tests(
    run_wrapper_unit_tests
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    PROPERTIES LABELS unit
    DISCOVERY_MODE PRE_TEST
)

if(UFEEL_ENABLE_COVERAGE)
    target_compile_options(run_wrapper_unit_tests PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_link_options(run_wrapper_unit_tests PRIVATE ${COVERAGE_LINK_OPTIONS})
endif()
