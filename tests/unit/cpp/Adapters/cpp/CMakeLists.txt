if(NOT TARGET ufeel_cpp)
    add_subdirectory("${CMAKE_SOURCE_DIR}/Adapters/cpp/UFeel" "${CMAKE_BINARY_DIR}/Adapters/cpp/UFeel")
endif()

add_executable(
    run_cpp_adapter_unit_tests

    Calibration/TestEmotionCalibration.cpp
    Calibration/TestEmotionCalibrationResult.cpp
    Calibration/TestEyeTrackingCalibration.cpp
    Calibration/TestEyeTrackingCalibrationResult.cpp
    Configuration/TestEmotionCalibrationProfileStore.cpp
    Configuration/TestEyeTrackingCalibrationProfileStore.cpp
    Configuration/TestPackageLayout.cpp
    Configuration/TestPeopleStore.cpp
    Model/TestDetection.cpp
    Model/TestEmotionResult.cpp
    Model/TestFrameSource.cpp
    Model/TestStatus.cpp
    Native/TestError.cpp
    Native/TestLog.cpp
    Native/TestProcessor.cpp
    Native/TestVersion.cpp
    Pipeline/TestEyeTrackingSmoother.cpp
    Pipeline/TestFeatureDemand.cpp
    Pipeline/TestFeatureScheduler.cpp
    Pipeline/TestLatestFrameCapture.cpp
    Pipeline/TestSession.cpp
    Rules/TestRuleSet.cpp
    Text/TestText.cpp
)

target_include_directories(run_cpp_adapter_unit_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
    "${WRAPPER_DIR}/src/include"
    "${LIBRARY_DIR}/include"
)

target_include_directories(run_cpp_adapter_unit_tests SYSTEM PRIVATE
    "${OPENCV_DIR}/include/opencv4"
    "${TFLITE_DIR}/include"
)

target_compile_definitions(run_cpp_adapter_unit_tests PRIVATE
    UFEEL_TEST_VERSION="${UFEEL_VERSION}"
)

target_link_libraries(
    run_cpp_adapter_unit_tests
    PRIVATE
        GTest::gtest_main
        ufeel_cpp
        ufeel_feature_flags
        opencv_core
)

include(GoogleTest)

gtest_discover_tests(
    run_cpp_adapter_unit_tests
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    PROPERTIES LABELS unit
    DISCOVERY_MODE PRE_TEST
)

if(UFEEL_ENABLE_COVERAGE)
    foreach(target IN ITEMS ufeel_cpp run_cpp_adapter_unit_tests)
        target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endforeach()

    target_link_options(run_cpp_adapter_unit_tests PRIVATE ${COVERAGE_LINK_OPTIONS})
endif()
