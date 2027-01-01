cmake_minimum_required(VERSION 3.24)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" UFEEL_VERSION LIMIT_COUNT 1)
string(STRIP "${UFEEL_VERSION}" UFEEL_VERSION)
if(NOT UFEEL_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)(-[0-9A-Za-z.-]+)?$")
    message(FATAL_ERROR "VERSION must be MAJOR.MINOR.PATCH[-PRERELEASE], got '${UFEEL_VERSION}'")
endif()

project(ufeel_detection_library VERSION "${CMAKE_MATCH_1}" LANGUAGES C CXX)

if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
else()
    add_link_options("-Wl,--disable-new-dtags")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH FALSE)

option(CLANG_TIDY_COLOR "Force colored clang-tidy diagnostics" ON)
option(ENABLE_CLANG_TIDY "Run clang-tidy as part of the compilation" OFF)
option(CLANG_TIDY_AS_ERRORS "Honour the WarningsAsErrors list in .clang-tidy" ON)
option(UFEEL_ENABLE_EMOTIONS "Build emotion detection support" ON)
option(UFEEL_ENABLE_EYE_TRACKING "Build eye tracking support" ON)
option(UFEEL_ENABLE_SPEECH_TO_TEXT "Build speech-to-text support" ON)
option(UFEEL_ENABLE_HEART_RATE "Build heart-rate support" ON)
option(UFEEL_ENABLE_HAND_TRACKING "Build hand tracking support" ON)
option(UFEEL_ENABLE_BODY_TRACKING "Build body tracking support" ON)
option(UFEEL_ENABLE_FACE_RECOGNITION "Build face recognition support" ON)
option(UFEEL_SPLIT_DEBUG_INFO "Build the wrapper debug info and package it in .debug/" ON)
option(UFEEL_ENABLE_SANITIZERS "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(UFEEL_ENABLE_SANITIZERS)
    add_compile_options(
        -fsanitize=address,undefined
        -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer
    )
    add_link_options(-fsanitize=address,undefined)
endif()

set(UFEEL_SPEECH_LANGUAGES "all" CACHE STRING
    "Vosk model languages to package, semicolon-separated (e.g. fr;en-us), or all")

if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy)

    if(CLANG_TIDY_EXE)
        set(CLANG_TIDY_COMMAND
            "${CLANG_TIDY_EXE}"
            "--header-filter=^${CMAKE_SOURCE_DIR}/(Library|Wrapper)/"
            "--extra-arg=-Wno-unknown-warning-option"
        )

        if(CLANG_TIDY_COLOR)
            list(APPEND CLANG_TIDY_COMMAND "--use-color")
        endif()

        if(NOT CLANG_TIDY_AS_ERRORS)
            list(APPEND CLANG_TIDY_COMMAND "--warnings-as-errors=-*")
        endif()

        message(STATUS "clang-tidy enabled: ${CLANG_TIDY_EXE}")
    else()
        message(WARNING "clang-tidy requested but not found, skipping")
    endif()
endif()

set(THIRDPARTY_DIR "${CMAKE_SOURCE_DIR}/3rdparty")
set(LIBRARY_DIR "${CMAKE_SOURCE_DIR}/Library")
set(WRAPPER_DIR "${CMAKE_SOURCE_DIR}/Wrapper")
set(MODELS_DIR "${CMAKE_SOURCE_DIR}/models")

set(UFEEL_DEPS_PREFIX "" CACHE PATH "Install prefix of the dependencies built by ./build.sh deps")
if(NOT EXISTS "${UFEEL_DEPS_PREFIX}/.complete")
    message(FATAL_ERROR "UFEEL_DEPS_PREFIX ('${UFEEL_DEPS_PREFIX}') does not point to built dependencies. Run ./build.sh deps, or configure through ./build.sh")
endif()

set(OPENCV_DIR "${UFEEL_DEPS_PREFIX}")
set(TFLITE_DIR "${UFEEL_DEPS_PREFIX}")
set(TFLITE_LIBRARY_DIR "${UFEEL_DEPS_PREFIX}/lib/tensorflow-lite")
set(VOSK_DIR "${UFEEL_DEPS_PREFIX}")
set(VOSK_LICENSES_DIR "${THIRDPARTY_DIR}/vosk/licenses")
set(PORTAUDIO_DIR "${UFEEL_DEPS_PREFIX}")
set(JSON_DIR "${THIRDPARTY_DIR}/json")

set(CMAKE_BUILD_RPATH "${UFEEL_DEPS_PREFIX}/lib")

set(UFEEL_REQUIRED_DIRS "${MODELS_DIR}")
if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_SPEECH_TO_TEXT OR UFEEL_ENABLE_HEART_RATE)
    list(APPEND UFEEL_REQUIRED_DIRS "${JSON_DIR}")
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    list(APPEND UFEEL_REQUIRED_DIRS "${VOSK_LICENSES_DIR}")
endif()

foreach(DIR IN LISTS UFEEL_REQUIRED_DIRS)
    if(NOT IS_DIRECTORY "${DIR}")
        message(FATAL_ERROR "Required directory not found: ${DIR}")
    endif()
endforeach()

unset(OpenCV_DIR CACHE)
unset(CURL_DIR CACHE)

find_package(OpenCV 4.8.1 EXACT CONFIG REQUIRED
    COMPONENTS core imgproc imgcodecs videoio dnn objdetect
    PATHS "${UFEEL_DEPS_PREFIX}" NO_DEFAULT_PATH
)

if(UFEEL_ENABLE_HEART_RATE)
    find_package(Threads REQUIRED)
    find_package(CURL CONFIG REQUIRED PATHS "${UFEEL_DEPS_PREFIX}" NO_DEFAULT_PATH)
    include("${UFEEL_DEPS_PREFIX}/lib/cmake/cpr/cprTargets.cmake")
    if(NOT WIN32)
        set(UFEEL_DBUS_LIBRARY "${UFEEL_DEPS_PREFIX}/lib/libdbus-1.a")
        if(NOT EXISTS "${UFEEL_DBUS_LIBRARY}")
            message(FATAL_ERROR "${UFEEL_DBUS_LIBRARY} is missing. Run ./build.sh deps, or configure through ./build.sh")
        endif()
        add_library(ufeel_dbus STATIC IMPORTED)
        set_target_properties(ufeel_dbus PROPERTIES
            IMPORTED_LOCATION "${UFEEL_DBUS_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${UFEEL_DEPS_PREFIX}/include/dbus-1.0;${UFEEL_DEPS_PREFIX}/lib/dbus-1.0/include"
            INTERFACE_COMPILE_DEFINITIONS DBUS_STATIC_BUILD
            INTERFACE_LINK_LIBRARIES Threads::Threads
        )
    endif()
endif()

if(NOT WIN32)
    find_program(PATCHELF_EXECUTABLE NAMES patchelf REQUIRED)
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT AND NOT WIN32)
    find_path(PULSEAUDIO_INCLUDE_DIR pulse/pulseaudio.h REQUIRED)
    find_library(PULSEAUDIO_LIBRARY pulse REQUIRED)
    file(REAL_PATH "${PORTAUDIO_DIR}/lib/libportaudio.so.2" PORTAUDIO_LIBRARY_FILE)
endif()

set(OPENCV_CORE_LIBRARIES opencv_core opencv_imgproc opencv_imgcodecs opencv_videoio)
set(OPENCV_LIBRARIES ${OPENCV_CORE_LIBRARIES} opencv_dnn opencv_objdetect)
set(OPENCV_RUNTIME_TARGETS ${OPENCV_CORE_LIBRARIES})
if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_EYE_TRACKING OR UFEEL_ENABLE_FACE_RECOGNITION)
    list(APPEND OPENCV_RUNTIME_TARGETS
        opencv_dnn opencv_objdetect opencv_calib3d opencv_features2d opencv_flann
    )
endif()

file(GLOB_RECURSE TFLITE_DEPENDENCY_LIBRARIES
    CONFIGURE_DEPENDS
    "${TFLITE_LIBRARY_DIR}/deps/*${CMAKE_STATIC_LIBRARY_SUFFIX}"
)
set(TFLITE_STATIC_LIBRARIES
    "${TFLITE_LIBRARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}tensorflow-lite${CMAKE_STATIC_LIBRARY_SUFFIX}"
    ${TFLITE_DEPENDENCY_LIBRARIES}
)
set(TFLITE_FEATURE_TARGETS)
if(UFEEL_ENABLE_EYE_TRACKING)
    list(APPEND TFLITE_FEATURE_TARGETS ufeel_feature_eye_tracking)
endif()
if(UFEEL_ENABLE_HAND_TRACKING)
    list(APPEND TFLITE_FEATURE_TARGETS ufeel_feature_hand_tracking)
endif()
if(UFEEL_ENABLE_BODY_TRACKING)
    list(APPEND TFLITE_FEATURE_TARGETS ufeel_feature_body_tracking)
endif()
set(TFLITE_LINK_LIBRARIES)
if(TFLITE_FEATURE_TARGETS)
    list(APPEND TFLITE_FEATURE_TARGETS ufeel_tflite_inference)
    if(WIN32)
        set(TFLITE_LINK_LIBRARIES ${TFLITE_FEATURE_TARGETS} ${TFLITE_STATIC_LIBRARIES})
    else()
        set(TFLITE_LINK_LIBRARIES
            "$<LINK_GROUP:RESCAN,${TFLITE_FEATURE_TARGETS},${TFLITE_STATIC_LIBRARIES}>"
        )
    endif()
endif()

if(WIN32)
    set(VOSK_LIBRARY "${VOSK_DIR}/lib/libvosk.lib")
    set(VOSK_RUNTIME_LIBRARIES
        "${VOSK_DIR}/bin/libvosk.dll"
        "${VOSK_DIR}/bin/libgcc_s_seh-1.dll"
        "${VOSK_DIR}/bin/libstdc++-6.dll"
        "${VOSK_DIR}/bin/libwinpthread-1.dll"
    )
    set(PORTAUDIO_LIBRARY "${PORTAUDIO_DIR}/lib/portaudio.lib")
    set(PORTAUDIO_RUNTIME_LIBRARY "${PORTAUDIO_DIR}/bin/portaudio.dll")
else()
    set(VOSK_LIBRARY "${VOSK_DIR}/lib/libvosk.so")
    set(VOSK_RUNTIME_LIBRARIES "${VOSK_LIBRARY}")
    set(PORTAUDIO_LIBRARY "${PORTAUDIO_DIR}/lib/libportaudio.so")
endif()

add_library(ufeel_log STATIC
    ${LIBRARY_DIR}/src/Utils/Log.cpp
    ${LIBRARY_DIR}/src/Utils/Utf8Path.cpp
)

target_include_directories(ufeel_log
    PUBLIC
        "${LIBRARY_DIR}/include"
)

if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_FACE_RECOGNITION)
    add_library(ufeel_face_detection STATIC
        ${LIBRARY_DIR}/src/Emotions/Inference/FaceDetector.cpp
    )
endif()

if(UFEEL_ENABLE_EMOTIONS)
    add_library(ufeel_feature_emotions STATIC
        ${LIBRARY_DIR}/src/Emotions/EmotionCalibrationModel.cpp
        ${LIBRARY_DIR}/src/Emotions/EmotionModelSpec.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/AffectTracker.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/EmotionTracker.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/FaceCrop.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/InferencePipeline.cpp
        ${LIBRARY_DIR}/src/Emotions/EmotionDetector.cpp
    )
endif()

if(TFLITE_FEATURE_TARGETS)
    add_library(ufeel_tflite_inference STATIC
        ${LIBRARY_DIR}/src/Inference/CropRegion.cpp
        ${LIBRARY_DIR}/src/Inference/Detection.cpp
        ${LIBRARY_DIR}/src/Inference/ModelLoader.cpp
        ${LIBRARY_DIR}/src/Inference/OneEuroFilter.cpp
    )
endif()

if(UFEEL_ENABLE_EYE_TRACKING)
    add_library(ufeel_feature_eye_tracking STATIC
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/DetectionPostProcess.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/FaceDetection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/FaceLandmark.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/IrisLandmark.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeAnatomy.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeBlinkTracker.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeGazeDirection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingCalibrationModel.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingDetector.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingDriftCorrection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingFilter.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingGeometry.cpp
    )
endif()

if(UFEEL_ENABLE_HAND_TRACKING)
    add_library(ufeel_feature_hand_tracking STATIC
        ${LIBRARY_DIR}/src/HandTracking/HandFingers.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandGestureModel.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandInteraction.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandLandmarkModel.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandRegion.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandSmoother.cpp
        ${LIBRARY_DIR}/src/HandTracking/HandTrackingDetector.cpp
        ${LIBRARY_DIR}/src/HandTracking/PalmDetectionModel.cpp
    )
endif()

if(UFEEL_ENABLE_BODY_TRACKING)
    add_library(ufeel_feature_body_tracking STATIC
        ${LIBRARY_DIR}/src/BodyTracking/BodyDetectionModel.cpp
        ${LIBRARY_DIR}/src/BodyTracking/BodyLandmarkModel.cpp
        ${LIBRARY_DIR}/src/BodyTracking/BodyPose.cpp
        ${LIBRARY_DIR}/src/BodyTracking/BodyRegion.cpp
        ${LIBRARY_DIR}/src/BodyTracking/BodyTrackingDetector.cpp
    )
endif()

if(UFEEL_ENABLE_FACE_RECOGNITION)
    add_library(ufeel_feature_face_recognition STATIC
        ${LIBRARY_DIR}/src/FaceRecognition/FaceRecognitionDetector.cpp
        ${LIBRARY_DIR}/src/FaceRecognition/KnownPeople.cpp
    )
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    add_library(ufeel_feature_speech_to_text STATIC
        ${LIBRARY_DIR}/src/SpeechToText/AudioCapture.cpp
        $<$<PLATFORM_ID:Linux>:${LIBRARY_DIR}/src/SpeechToText/PulseSources.cpp>
        ${LIBRARY_DIR}/src/SpeechToText/SpeechRecognizer.cpp
        ${LIBRARY_DIR}/src/SpeechToText/SpeechToTextDetector.cpp
        $<$<PLATFORM_ID:Windows>:${LIBRARY_DIR}/src/SpeechToText/WasapiEndpoints.cpp>
    )
endif()

if(UFEEL_ENABLE_HEART_RATE)
    add_library(ufeel_feature_heart_rate STATIC
        ${LIBRARY_DIR}/src/HeartRate/HeartRateDetector.cpp
        ${LIBRARY_DIR}/src/HeartRate/HeartRateMeasurement.cpp
        $<$<PLATFORM_ID:Linux>:${LIBRARY_DIR}/src/HeartRate/BleHeartRateSource.cpp>
        $<$<PLATFORM_ID:Windows>:${LIBRARY_DIR}/src/HeartRate/BleHeartRateSourceWindows.cpp>
        ${LIBRARY_DIR}/src/HeartRate/HeartRateSource.cpp
        ${LIBRARY_DIR}/src/HeartRate/SensorHeartRateSource.cpp
        ${LIBRARY_DIR}/src/HeartRate/WatchHeartRateSource.cpp
    )
endif()

add_library(ufeel_detection_library STATIC
    ${LIBRARY_DIR}/src/DataProcessor.cpp
    $<$<PLATFORM_ID:Linux>:${LIBRARY_DIR}/src/Utils/CameraList.cpp>
    $<$<PLATFORM_ID:Windows>:${LIBRARY_DIR}/src/Utils/CameraListWindows.cpp>
    ${LIBRARY_DIR}/src/Utils/CameraReader.cpp
)

if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_FACE_RECOGNITION OR TFLITE_FEATURE_TARGETS)
    target_sources(ufeel_detection_library PRIVATE ${LIBRARY_DIR}/src/Utils/VideoFileReader.cpp)
endif()

set(UFEEL_FEATURE_TARGETS)
if(UFEEL_ENABLE_EMOTIONS)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_emotions)
endif()
if(UFEEL_ENABLE_EYE_TRACKING)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_eye_tracking)
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_speech_to_text)
endif()
if(UFEEL_ENABLE_HEART_RATE)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_heart_rate)
endif()
if(UFEEL_ENABLE_HAND_TRACKING)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_hand_tracking)
endif()
if(UFEEL_ENABLE_BODY_TRACKING)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_body_tracking)
endif()
if(UFEEL_ENABLE_FACE_RECOGNITION)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_feature_face_recognition)
endif()
if(TARGET ufeel_face_detection)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_face_detection)
endif()
if(TARGET ufeel_tflite_inference)
    list(APPEND UFEEL_FEATURE_TARGETS ufeel_tflite_inference)
endif()

foreach(FEATURE_TARGET IN LISTS UFEEL_FEATURE_TARGETS)
    target_include_directories(${FEATURE_TARGET}
        PUBLIC
            "${LIBRARY_DIR}/include"
    )
    target_link_libraries(${FEATURE_TARGET} PUBLIC ufeel_log)
    target_include_directories(${FEATURE_TARGET}
        SYSTEM PUBLIC
            "${OPENCV_DIR}/include/opencv4"
            "${TFLITE_DIR}/include"
            "${VOSK_DIR}/include"
            "${PORTAUDIO_DIR}/include"
            "${JSON_DIR}/include"
    )
endforeach()

target_include_directories(ufeel_detection_library
    PUBLIC
        "${LIBRARY_DIR}/include"
)

target_include_directories(ufeel_detection_library
    SYSTEM PUBLIC
        "${OPENCV_DIR}/include/opencv4"
        "${TFLITE_DIR}/include"
        "${VOSK_DIR}/include"
        "${PORTAUDIO_DIR}/include"
        "${JSON_DIR}/include"
)

target_link_libraries(ufeel_detection_library
    PUBLIC
        ${OPENCV_CORE_LIBRARIES}
        ufeel_log
        $<$<BOOL:${UFEEL_ENABLE_EMOTIONS}>:ufeel_feature_emotions>
        $<$<BOOL:${UFEEL_ENABLE_EYE_TRACKING}>:ufeel_feature_eye_tracking>
        $<$<BOOL:${UFEEL_ENABLE_SPEECH_TO_TEXT}>:ufeel_feature_speech_to_text>
        $<$<BOOL:${UFEEL_ENABLE_HEART_RATE}>:ufeel_feature_heart_rate>
        $<$<BOOL:${UFEEL_ENABLE_HAND_TRACKING}>:ufeel_feature_hand_tracking>
        $<$<BOOL:${UFEEL_ENABLE_BODY_TRACKING}>:ufeel_feature_body_tracking>
        $<$<BOOL:${UFEEL_ENABLE_FACE_RECOGNITION}>:ufeel_feature_face_recognition>
)

if(WIN32)
    target_link_libraries(ufeel_detection_library PRIVATE mf mfplat mfuuid ole32)
endif()

add_library(ufeel_feature_flags INTERFACE)

target_compile_definitions(ufeel_feature_flags
    INTERFACE
        UFEEL_ENABLE_EMOTIONS=$<BOOL:${UFEEL_ENABLE_EMOTIONS}>
        UFEEL_ENABLE_EYE_TRACKING=$<BOOL:${UFEEL_ENABLE_EYE_TRACKING}>
        UFEEL_ENABLE_SPEECH_TO_TEXT=$<BOOL:${UFEEL_ENABLE_SPEECH_TO_TEXT}>
        UFEEL_ENABLE_HEART_RATE=$<BOOL:${UFEEL_ENABLE_HEART_RATE}>
        UFEEL_ENABLE_HAND_TRACKING=$<BOOL:${UFEEL_ENABLE_HAND_TRACKING}>
        UFEEL_ENABLE_BODY_TRACKING=$<BOOL:${UFEEL_ENABLE_BODY_TRACKING}>
        UFEEL_ENABLE_FACE_RECOGNITION=$<BOOL:${UFEEL_ENABLE_FACE_RECOGNITION}>
)

target_link_libraries(ufeel_detection_library PUBLIC ufeel_feature_flags)

if(UFEEL_ENABLE_EMOTIONS)
    target_link_libraries(ufeel_feature_emotions PUBLIC ufeel_face_detection)
endif()

if(UFEEL_ENABLE_FACE_RECOGNITION)
    target_link_libraries(ufeel_feature_face_recognition PUBLIC ufeel_face_detection)
endif()

if(TARGET ufeel_face_detection)
    target_link_libraries(ufeel_face_detection PUBLIC ${OPENCV_LIBRARIES})
endif()

if(TARGET ufeel_tflite_inference)
    target_link_libraries(ufeel_tflite_inference PUBLIC ${OPENCV_CORE_LIBRARIES})
    target_compile_definitions(ufeel_tflite_inference PUBLIC TFL_STATIC_LIBRARY_BUILD)
endif()

if(UFEEL_ENABLE_EYE_TRACKING)
    target_link_libraries(ufeel_feature_eye_tracking PUBLIC ${OPENCV_LIBRARIES} ufeel_tflite_inference)
endif()

if(UFEEL_ENABLE_HAND_TRACKING)
    target_link_libraries(ufeel_feature_hand_tracking PUBLIC ${OPENCV_CORE_LIBRARIES} ufeel_tflite_inference)
endif()

if(UFEEL_ENABLE_BODY_TRACKING)
    target_link_libraries(ufeel_feature_body_tracking PUBLIC ${OPENCV_CORE_LIBRARIES} ufeel_tflite_inference)
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    target_link_libraries(ufeel_feature_speech_to_text
        PUBLIC
            "${VOSK_LIBRARY}"
            "${PORTAUDIO_LIBRARY}"
    )
    if(WIN32)
        target_link_libraries(ufeel_feature_speech_to_text PRIVATE ole32)
    else()
        target_link_libraries(ufeel_feature_speech_to_text PRIVATE "${PULSEAUDIO_LIBRARY}")
        target_include_directories(ufeel_feature_speech_to_text SYSTEM PRIVATE "${PULSEAUDIO_INCLUDE_DIR}")
    endif()
endif()

if(UFEEL_ENABLE_HEART_RATE)
    target_link_libraries(ufeel_feature_heart_rate
        PUBLIC
            cpr::cpr
    )
    target_link_libraries(ufeel_feature_heart_rate PRIVATE
        $<$<PLATFORM_ID:Linux>:ufeel_dbus>
        $<$<PLATFORM_ID:Windows>:ws2_32>
        $<$<PLATFORM_ID:Windows>:windowsapp>
    )
endif()

option(UFEEL_ENABLE_COVERAGE "Enable LLVM source-based coverage" OFF)
set(COVERAGE_LINK_OPTIONS $<$<NOT:$<PLATFORM_ID:Windows>>:-fprofile-instr-generate>)

if(UFEEL_ENABLE_COVERAGE)
    target_compile_options(ufeel_detection_library PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_compile_options(ufeel_log PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_link_options(ufeel_detection_library INTERFACE ${COVERAGE_LINK_OPTIONS})

    foreach(FEATURE_TARGET IN LISTS UFEEL_FEATURE_TARGETS)
        target_compile_options(${FEATURE_TARGET} PRIVATE
            -fprofile-instr-generate
            -fcoverage-mapping
        )
    endforeach()

endif()

add_subdirectory(Wrapper)

if(UFEEL_ENABLE_COVERAGE)
    target_compile_options(ufeel_wrapper PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_link_options(ufeel_wrapper PRIVATE ${COVERAGE_LINK_OPTIONS})
endif()

if(UFEEL_SPLIT_DEBUG_INFO)
    foreach(DEBUG_TARGET IN LISTS UFEEL_FEATURE_TARGETS ITEMS ufeel_log ufeel_detection_library ufeel_wrapper)
        target_compile_options(${DEBUG_TARGET} PRIVATE
            $<IF:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>,/Z7,-g>
        )
    endforeach()
endif()

if(CLANG_TIDY_COMMAND)
    set_target_properties(
        ufeel_detection_library
        ufeel_wrapper
        PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_COMMAND}"
    )
endif()

if(WIN32)
    install(IMPORTED_RUNTIME_ARTIFACTS ${OPENCV_RUNTIME_TARGETS} RUNTIME DESTINATION .)
    if(UFEEL_ENABLE_SPEECH_TO_TEXT)
        install(FILES ${VOSK_RUNTIME_LIBRARIES} "${PORTAUDIO_RUNTIME_LIBRARY}" DESTINATION .)
    endif()
else()
    install(IMPORTED_RUNTIME_ARTIFACTS ${OPENCV_RUNTIME_TARGETS} LIBRARY DESTINATION dependencies)

    if(UFEEL_ENABLE_SPEECH_TO_TEXT)
        install(
            FILES "${PORTAUDIO_LIBRARY_FILE}"
            RENAME libportaudio.so.2
            DESTINATION dependencies
        )
        install(FILES ${VOSK_RUNTIME_LIBRARIES} DESTINATION dependencies)
    endif()

    configure_file(
        "${CMAKE_SOURCE_DIR}/cmake/ConfigureDependencies.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/ConfigureDependencies.cmake"
        @ONLY
    )

    install(
        SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/ConfigureDependencies.cmake"
    )
endif()

if(UFEEL_ENABLE_EMOTIONS)
    install(DIRECTORY "${MODELS_DIR}/Emotions/" DESTINATION models/Emotions)
endif()
if(UFEEL_ENABLE_EYE_TRACKING)
    install(DIRECTORY "${MODELS_DIR}/EyeTracking/" DESTINATION models/EyeTracking)
endif()
if(UFEEL_ENABLE_HAND_TRACKING)
    install(DIRECTORY "${MODELS_DIR}/HandTracking/" DESTINATION models/HandTracking)
endif()
if(UFEEL_ENABLE_BODY_TRACKING)
    install(DIRECTORY "${MODELS_DIR}/BodyTracking/" DESTINATION models/BodyTracking)
endif()
if(UFEEL_ENABLE_FACE_RECOGNITION)
    install(DIRECTORY "${MODELS_DIR}/FaceRecognition/" DESTINATION models/FaceRecognition)
    if(NOT UFEEL_ENABLE_EMOTIONS)
        install(
            FILES
                "${MODELS_DIR}/Emotions/face_detection_yunet_2023mar.onnx"
                "${MODELS_DIR}/Emotions/LICENSE.yunet"
            DESTINATION models/Emotions
        )
    endif()
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    if(UFEEL_SPEECH_LANGUAGES STREQUAL "all")
        install(DIRECTORY "${MODELS_DIR}/SpeechToText/" DESTINATION models/SpeechToText)
    else()
        foreach(language IN LISTS UFEEL_SPEECH_LANGUAGES)
            file(GLOB speech_models LIST_DIRECTORIES true
                "${MODELS_DIR}/SpeechToText/vosk-model-small-${language}-[0-9]*")
            if(NOT speech_models)
                message(FATAL_ERROR "No speech model for '${language}' in ${MODELS_DIR}/SpeechToText")
            endif()
            install(DIRECTORY ${speech_models} DESTINATION models/SpeechToText)
        endforeach()
    endif()
endif()

install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION .)
install(DIRECTORY "${OPENCV_DIR}/share/licenses/opencv4/" DESTINATION licenses/opencv4)
if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_SPEECH_TO_TEXT OR UFEEL_ENABLE_HEART_RATE)
    install(DIRECTORY "${JSON_DIR}/share/licenses/" DESTINATION licenses)
endif()
if(TFLITE_FEATURE_TARGETS)
    install(DIRECTORY "${TFLITE_DIR}/share/tensorflowlite/licenses/" DESTINATION licenses)
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    if(WIN32)
        install(DIRECTORY "${VOSK_LICENSES_DIR}/" DESTINATION licenses)
    else()
        install(DIRECTORY "${VOSK_LICENSES_DIR}/" DESTINATION licenses PATTERN mingw-w64 EXCLUDE)
    endif()
    install(FILES "${THIRDPARTY_DIR}/portaudio/LICENSE.txt" DESTINATION licenses/portaudio)
endif()
if(UFEEL_ENABLE_HEART_RATE)
    install(FILES "${THIRDPARTY_DIR}/cpr/LICENSE" DESTINATION licenses/cpr)
    install(FILES "${UFEEL_DEPS_PREFIX}/share/licenses/curl/COPYING" DESTINATION licenses/curl)
    if(NOT WIN32)
        install(DIRECTORY "${UFEEL_DEPS_PREFIX}/share/licenses/dbus/" DESTINATION licenses/dbus)
    endif()
endif()

add_subdirectory(Adapters)

option(UFEEL_BUILD_TOOLS "Build the developer tools" ON)

if(UFEEL_BUILD_TOOLS AND UFEEL_ENABLE_SPEECH_TO_TEXT)
    add_executable(ufeel_speech_eval Tools/speech-eval/main.cpp)
    target_link_libraries(ufeel_speech_eval PRIVATE ufeel_feature_speech_to_text)
endif()

if(UFEEL_BUILD_TOOLS AND UFEEL_ENABLE_EYE_TRACKING)
    add_subdirectory(Tools/gaze-eval)
endif()

option(UFEEL_BUILD_TESTS "Build unit tests" ON)

if(UFEEL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# TODO: remove the 'k' usage for constants -> find a cleaner solution
