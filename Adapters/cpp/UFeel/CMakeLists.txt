cmake_minimum_required(VERSION 3.20)

if(NOT TARGET ufeel_wrapper)
    if(WIN32)
        set(ufeel_platform windows)
    elseif(APPLE)
        set(ufeel_platform macos)
    else()
        set(ufeel_platform linux)
    endif()
    set(UFEEL_PACKAGE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../${ufeel_platform}" CACHE PATH
        "UFeel package of this platform, next to the adapters/ folder of a release or of package/release")

    cmake_path(ABSOLUTE_PATH UFEEL_PACKAGE_DIR NORMALIZE OUTPUT_VARIABLE ufeel_package_dir)
    set(ufeel_wrapper_name
        "${CMAKE_SHARED_LIBRARY_PREFIX}ufeel_wrapper${CMAKE_SHARED_LIBRARY_SUFFIX}")

    if(NOT EXISTS "${ufeel_package_dir}/${ufeel_wrapper_name}" OR
       NOT EXISTS "${ufeel_package_dir}/include/ufeel.h")
        message(FATAL_ERROR
            "No UFeel package in '${ufeel_package_dir}': put adapters/ next to the ${ufeel_platform}/ "
            "package, or set UFEEL_PACKAGE_DIR to the directory holding ${ufeel_wrapper_name} and "
            "include/ufeel.h")
    endif()

    add_library(ufeel_wrapper SHARED IMPORTED GLOBAL)
    set_target_properties(ufeel_wrapper PROPERTIES
        IMPORTED_LOCATION "${ufeel_package_dir}/${ufeel_wrapper_name}"
        INTERFACE_INCLUDE_DIRECTORIES "${ufeel_package_dir}/include"
    )
    if(WIN32)
        set_target_properties(ufeel_wrapper PROPERTIES
            IMPORTED_IMPLIB "${ufeel_package_dir}/lib/ufeel_wrapper.lib"
        )
    endif()
endif()

find_package(Threads REQUIRED)

add_library(ufeel_cpp STATIC
    src/Calibration/EmotionCalibration.cpp
    src/Calibration/EmotionCalibrationResult.cpp
    src/Calibration/EyeTrackingCalibration.cpp
    src/Calibration/EyeTrackingCalibrationResult.cpp
    src/Configuration/EmotionCalibrationProfileStore.cpp
    src/Configuration/EyeTrackingCalibrationProfileStore.cpp
    src/Configuration/PackageLayout.cpp
    src/Configuration/ProfileStorage.cpp
    src/Model/Detection.cpp
    src/Model/EmotionResult.cpp
    src/Model/Status.cpp
    src/Native/Error.cpp
    src/Native/Log.cpp
    src/Native/Processor.cpp
    src/Native/Version.cpp
    src/Pipeline/EyeTrackingSmoother.cpp
    src/Pipeline/FeatureDemand.cpp
    src/Pipeline/FeatureScheduler.cpp
    src/Pipeline/LatestFrameCapture.cpp
    src/Pipeline/Session.cpp
    src/Rules/RuleSet.cpp
    src/Text/Text.cpp
)
add_library(ufeel::ufeel ALIAS ufeel_cpp)

target_include_directories(ufeel_cpp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(ufeel_cpp PUBLIC cxx_std_20)
target_link_libraries(ufeel_cpp PUBLIC ufeel_wrapper Threads::Threads)
set_target_properties(ufeel_cpp PROPERTIES POSITION_INDEPENDENT_CODE ON)
