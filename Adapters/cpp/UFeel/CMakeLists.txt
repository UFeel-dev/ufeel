cmake_minimum_required(VERSION 3.20)

if(NOT TARGET ufeel_wrapper)
    if(WIN32)
        set(ufeel_platform windows)
    elseif(APPLE)
        set(ufeel_platform macos)
    else()
        set(ufeel_platform linux)
    endif()
    set(UFEEL_PACKAGE_DIR "${CMAKE_CURRENT_LIST_DIR}/../${ufeel_platform}" CACHE PATH
        "UFeel package of this platform, next to UFeel/ in the adapter folder")
    option(UFEEL_CPP_PREBUILT "Link the ufeel_cpp library prebuilt in the package instead of building it" OFF)

    cmake_path(ABSOLUTE_PATH UFEEL_PACKAGE_DIR NORMALIZE OUTPUT_VARIABLE ufeel_package_dir)
    set(ufeel_wrapper_name
        "${CMAKE_SHARED_LIBRARY_PREFIX}ufeel_wrapper${CMAKE_SHARED_LIBRARY_SUFFIX}")

    if(NOT EXISTS "${ufeel_package_dir}/${ufeel_wrapper_name}" OR
       NOT EXISTS "${ufeel_package_dir}/include/ufeel.h")
        message(FATAL_ERROR
            "No UFeel package in '${ufeel_package_dir}': keep the ${ufeel_platform}/ package next to "
            "UFeel/, or set UFEEL_PACKAGE_DIR to the directory holding ${ufeel_wrapper_name} and "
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

if(UFEEL_CPP_PREBUILT)
    set(ufeel_cpp_library
        "${ufeel_package_dir}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}ufeel_cpp${CMAKE_STATIC_LIBRARY_SUFFIX}")
    if(NOT EXISTS "${ufeel_cpp_library}")
        message(FATAL_ERROR "UFEEL_CPP_PREBUILT is ON but '${ufeel_cpp_library}' does not exist")
    endif()

    add_library(ufeel_cpp STATIC IMPORTED GLOBAL)
    set_target_properties(ufeel_cpp PROPERTIES IMPORTED_LOCATION "${ufeel_cpp_library}")
    set(ufeel_cpp_scope INTERFACE)
else()
    add_library(ufeel_cpp STATIC
        src/Calibration/EmotionCalibration.cpp
        src/Calibration/EmotionCalibrationResult.cpp
        src/Calibration/EyeTrackingCalibration.cpp
        src/Calibration/EyeTrackingCalibrationResult.cpp
        src/Configuration/EmotionCalibrationProfileStore.cpp
        src/Configuration/EyeTrackingCalibrationProfileStore.cpp
        src/Configuration/PackageLayout.cpp
        src/Configuration/PeopleStore.cpp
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
    set_target_properties(ufeel_cpp PROPERTIES POSITION_INDEPENDENT_CODE ON)
    set(ufeel_cpp_scope PUBLIC)
endif()
add_library(ufeel::ufeel ALIAS ufeel_cpp)

target_include_directories(ufeel_cpp ${ufeel_cpp_scope} "${CMAKE_CURRENT_LIST_DIR}/include")
target_compile_features(ufeel_cpp ${ufeel_cpp_scope} cxx_std_20)
target_link_libraries(ufeel_cpp ${ufeel_cpp_scope} ufeel_wrapper Threads::Threads)
