cmake_minimum_required(VERSION 3.24)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" UFEEL_VERSION LIMIT_COUNT 1)
string(STRIP "${UFEEL_VERSION}" UFEEL_VERSION)
if(NOT UFEEL_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)(-[0-9A-Za-z.-]+)?$")
    message(FATAL_ERROR "VERSION must be MAJOR.MINOR.PATCH[-PRERELEASE], got '${UFEEL_VERSION}'")
endif()

project(ufeel_detection_library VERSION "${CMAKE_MATCH_1}" LANGUAGES CXX)

if(WIN32)
    set(UFEEL_PLATFORM windows)
    # The prebuilt Windows dependencies use the release C runtime, which every configuration must share.
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
else()
    set(UFEEL_PLATFORM linux)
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
option(UFEEL_SPLIT_DEBUG_INFO "Package the wrapper debug info in .debug/ instead of the library" ON)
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

set(THIRDPARTY_DIR "${CMAKE_SOURCE_DIR}/3rdparty/${UFEEL_PLATFORM}")
set(SUBMODULES_DIR "${CMAKE_SOURCE_DIR}/3rdparty/linux")
set(LIBRARY_DIR "${CMAKE_SOURCE_DIR}/Library")
set(WRAPPER_DIR "${CMAKE_SOURCE_DIR}/Wrapper")
set(MODELS_DIR "${CMAKE_SOURCE_DIR}/models")

set(OPENCV_DIR "${THIRDPARTY_DIR}/opencv")
set(TFLITE_DIR "${THIRDPARTY_DIR}/tensorflowlite")
set(VOSK_DIR "${THIRDPARTY_DIR}/vosk")
set(JSON_DIR "${THIRDPARTY_DIR}/json")

set(UFEEL_DEPS_PREFIX "" CACHE PATH "Install prefix of the dependencies built from the 3rdparty submodules by ./build.sh deps")
set(PORTAUDIO_DIR "${UFEEL_DEPS_PREFIX}")
set(UFEEL_NEEDS_DEPS_PREFIX OFF)
if(UFEEL_ENABLE_SPEECH_TO_TEXT OR UFEEL_ENABLE_HEART_RATE)
    set(UFEEL_NEEDS_DEPS_PREFIX ON)
endif()

set(CMAKE_BUILD_RPATH "${OPENCV_DIR}/lib")
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    list(APPEND CMAKE_BUILD_RPATH "${PORTAUDIO_DIR}/lib")
endif()

set(UFEEL_REQUIRED_DIRS "${MODELS_DIR}")
list(APPEND UFEEL_REQUIRED_DIRS "${OPENCV_DIR}")
if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_EYE_TRACKING)
    list(APPEND UFEEL_REQUIRED_DIRS "${JSON_DIR}")
endif()
if(UFEEL_ENABLE_EYE_TRACKING)
    list(APPEND UFEEL_REQUIRED_DIRS "${TFLITE_DIR}")
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    list(APPEND UFEEL_REQUIRED_DIRS "${VOSK_DIR}")
endif()

foreach(DIR IN LISTS UFEEL_REQUIRED_DIRS)
    if(NOT IS_DIRECTORY "${DIR}")
        message(FATAL_ERROR "Required directory not found: ${DIR}")
    endif()
endforeach()

if(UFEEL_NEEDS_DEPS_PREFIX AND NOT EXISTS "${UFEEL_DEPS_PREFIX}/.complete")
    message(FATAL_ERROR "UFEEL_DEPS_PREFIX ('${UFEEL_DEPS_PREFIX}') does not point to built dependencies. Run ./build.sh deps, or configure through ./build.sh")
endif()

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

if(WIN32)
    set(OPENCV_LIBRARIES "${OPENCV_DIR}/lib/opencv_world481.lib")
    set(OPENCV_CORE_LIBRARIES "${OPENCV_LIBRARIES}")
    file(GLOB OPENCV_RUNTIME_LIBRARIES CONFIGURE_DEPENDS "${OPENCV_DIR}/bin/*.dll")

    file(GLOB_RECURSE TFLITE_DEPENDENCY_LIBRARIES
        CONFIGURE_DEPENDS
        "${TFLITE_DIR}/lib/deps/*.lib"
    )
    set(TFLITE_STATIC_LIBRARIES
        "${TFLITE_DIR}/lib/tensorflow-lite.lib"
        ${TFLITE_DEPENDENCY_LIBRARIES}
    )

    set(VOSK_LIBRARIES "${VOSK_DIR}/lib/libvosk.lib")
    file(GLOB VOSK_RUNTIME_LIBRARIES CONFIGURE_DEPENDS "${VOSK_DIR}/bin/*.dll")

    set(PORTAUDIO_LIBRARY "${PORTAUDIO_DIR}/lib/portaudio.lib")
    set(PORTAUDIO_RUNTIME_LIBRARY "${PORTAUDIO_DIR}/bin/portaudio.dll")
else()
    set(OPENCV_LIBRARIES
        "${OPENCV_DIR}/lib/libopencv_core.so"
        "${OPENCV_DIR}/lib/libopencv_imgproc.so"
        "${OPENCV_DIR}/lib/libopencv_imgcodecs.so"
        "${OPENCV_DIR}/lib/libopencv_dnn.so"
        "${OPENCV_DIR}/lib/libopencv_objdetect.so"
        "${OPENCV_DIR}/lib/libopencv_videoio.so"
    )
    set(OPENCV_CORE_LIBRARIES
        "${OPENCV_DIR}/lib/libopencv_core.so"
        "${OPENCV_DIR}/lib/libopencv_videoio.so"
        "${OPENCV_DIR}/lib/libopencv_imgproc.so"
    )

    file(GLOB_RECURSE TFLITE_DEPENDENCY_LIBRARIES
        CONFIGURE_DEPENDS
        "${TFLITE_DIR}/lib/deps/*.a"
    )
    set(TFLITE_STATIC_LIBRARIES
        "${TFLITE_DIR}/lib/libtensorflow-lite.a"
        ${TFLITE_DEPENDENCY_LIBRARIES}
    )

    set(VOSK_LIBRARIES
        "-Wl,--start-group"
        "${VOSK_DIR}/lib/libvosk.a"
        "${VOSK_DIR}/lib/kaldi/online2/kaldi-online2.a"
        "${VOSK_DIR}/lib/kaldi/decoder/kaldi-decoder.a"
        "${VOSK_DIR}/lib/kaldi/ivector/kaldi-ivector.a"
        "${VOSK_DIR}/lib/kaldi/gmm/kaldi-gmm.a"
        "${VOSK_DIR}/lib/kaldi/tree/kaldi-tree.a"
        "${VOSK_DIR}/lib/kaldi/feat/kaldi-feat.a"
        "${VOSK_DIR}/lib/kaldi/lat/kaldi-lat.a"
        "${VOSK_DIR}/lib/kaldi/lm/kaldi-lm.a"
        "${VOSK_DIR}/lib/kaldi/rnnlm/kaldi-rnnlm.a"
        "${VOSK_DIR}/lib/kaldi/hmm/kaldi-hmm.a"
        "${VOSK_DIR}/lib/kaldi/nnet3/kaldi-nnet3.a"
        "${VOSK_DIR}/lib/kaldi/transform/kaldi-transform.a"
        "${VOSK_DIR}/lib/kaldi/cudamatrix/kaldi-cudamatrix.a"
        "${VOSK_DIR}/lib/kaldi/matrix/kaldi-matrix.a"
        "${VOSK_DIR}/lib/kaldi/fstext/kaldi-fstext.a"
        "${VOSK_DIR}/lib/kaldi/util/kaldi-util.a"
        "${VOSK_DIR}/lib/kaldi/base/kaldi-base.a"
        "${VOSK_DIR}/lib/openfst/libfst.a"
        "${VOSK_DIR}/lib/openfst/libfstngram.a"
        "${VOSK_DIR}/lib/openblas/liblapack.a"
        "${VOSK_DIR}/lib/openblas/libf2c.a"
        "${VOSK_DIR}/lib/openblas/libblas.a"
        "${VOSK_DIR}/lib/openblas/libopenblas-r0.3.20.a"
        "-Wl,--end-group"
    )

    set(PORTAUDIO_LIBRARY "${PORTAUDIO_DIR}/lib/libportaudio.so")
endif()

add_library(ufeel_log STATIC
    ${LIBRARY_DIR}/src/Utils/Log.cpp
)

target_include_directories(ufeel_log
    PUBLIC
        "${LIBRARY_DIR}/include"
)

if(UFEEL_ENABLE_EMOTIONS)
    add_library(ufeel_feature_emotions STATIC
        ${LIBRARY_DIR}/src/Emotions/EmotionCalibrationModel.cpp
        ${LIBRARY_DIR}/src/Emotions/EmotionModelSpec.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/EmotionTracker.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/FaceDetector.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/FaceCrop.cpp
        ${LIBRARY_DIR}/src/Emotions/Inference/InferencePipeline.cpp
        ${LIBRARY_DIR}/src/Emotions/EmotionDetector.cpp
    )
endif()

if(UFEEL_ENABLE_EYE_TRACKING)
    add_library(ufeel_feature_eye_tracking STATIC
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/DetectionPostProcess.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/FaceDetection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/FaceLandmark.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/IrisLandmark.cpp
        ${LIBRARY_DIR}/src/EyeTracking/IrisDetection/ModelLoader.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeBlinkTracker.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeGazeDirection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingCalibrationModel.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingDetector.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingDriftCorrection.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingFilter.cpp
        ${LIBRARY_DIR}/src/EyeTracking/EyeTrackingGeometry.cpp
    )
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    add_library(ufeel_feature_speech_to_text STATIC
        ${LIBRARY_DIR}/src/SpeechToText/AudioCapture.cpp
        $<$<PLATFORM_ID:Linux>:${LIBRARY_DIR}/src/SpeechToText/PulseSources.cpp>
        ${LIBRARY_DIR}/src/SpeechToText/SpeechRecognizer.cpp
        ${LIBRARY_DIR}/src/SpeechToText/SpeechToTextDetector.cpp
    )
endif()

if(UFEEL_ENABLE_HEART_RATE)
    add_library(ufeel_feature_heart_rate STATIC
        ${LIBRARY_DIR}/src/HeartRate/HeartRateDetector.cpp
        ${LIBRARY_DIR}/src/HeartRate/HeartRateMeasurement.cpp
        $<$<PLATFORM_ID:Linux>:${LIBRARY_DIR}/src/HeartRate/BleHeartRateSource.cpp>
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
    ${LIBRARY_DIR}/src/Utils/VideoFileReader.cpp
)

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
)

target_link_libraries(ufeel_detection_library PUBLIC ufeel_feature_flags)

if(UFEEL_ENABLE_EMOTIONS)
    target_link_libraries(ufeel_feature_emotions
        PUBLIC
            ${OPENCV_LIBRARIES}
    )
endif()

if(UFEEL_ENABLE_EYE_TRACKING)
    target_link_libraries(ufeel_feature_eye_tracking PUBLIC ${OPENCV_LIBRARIES})
endif()

if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    target_link_libraries(ufeel_feature_speech_to_text
        PUBLIC
            ${VOSK_LIBRARIES}
            "${PORTAUDIO_LIBRARY}"
    )
    if(NOT WIN32)
        target_link_libraries(ufeel_feature_speech_to_text PRIVATE "${PULSEAUDIO_LIBRARY}")
        target_include_directories(ufeel_feature_speech_to_text SYSTEM PRIVATE "${PULSEAUDIO_INCLUDE_DIR}")
    endif()
endif()

if(UFEEL_ENABLE_HEART_RATE)
    target_link_libraries(ufeel_feature_heart_rate
        PUBLIC
            cpr::cpr
    )
    target_compile_definitions(ufeel_feature_heart_rate PUBLIC UFEEL_HAS_BLUEZ=$<PLATFORM_ID:Linux>)
    target_link_libraries(ufeel_feature_heart_rate PRIVATE
        $<$<PLATFORM_ID:Linux>:ufeel_dbus>
        $<$<PLATFORM_ID:Windows>:ws2_32>
    )
endif()

option(UFEEL_ENABLE_COVERAGE "Enable LLVM source-based coverage" OFF)

if(UFEEL_ENABLE_COVERAGE)
    target_compile_options(ufeel_detection_library PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_compile_options(ufeel_log PRIVATE
        -fprofile-instr-generate
        -fcoverage-mapping
    )

    target_link_options(ufeel_detection_library INTERFACE
        -fprofile-instr-generate
    )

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

    target_link_options(ufeel_wrapper PRIVATE
        -fprofile-instr-generate
    )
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
    install(FILES ${OPENCV_RUNTIME_LIBRARIES} DESTINATION .)
    if(UFEEL_ENABLE_SPEECH_TO_TEXT)
        install(FILES ${VOSK_RUNTIME_LIBRARIES} "${PORTAUDIO_RUNTIME_LIBRARY}" DESTINATION .)
    endif()
else()
    install(
        FILES
            "${OPENCV_DIR}/lib/libopencv_core.so.4.8.1"
        RENAME libopencv_core.so.408
        DESTINATION dependencies
    )
    install(
        FILES
            "${OPENCV_DIR}/lib/libopencv_videoio.so.4.8.1"
        RENAME libopencv_videoio.so.408
        DESTINATION dependencies
    )
    install(
        FILES
            "${OPENCV_DIR}/lib/libopencv_imgproc.so.4.8.1"
        RENAME libopencv_imgproc.so.408
        DESTINATION dependencies
    )
    install(
        FILES
            "${OPENCV_DIR}/lib/libopencv_imgcodecs.so.4.8.1"
        RENAME libopencv_imgcodecs.so.408
        DESTINATION dependencies
    )

    if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_EYE_TRACKING)
        install(
            FILES
                "${OPENCV_DIR}/lib/libopencv_dnn.so.4.8.1"
            RENAME libopencv_dnn.so.408
            DESTINATION dependencies
        )
        install(
            FILES
                "${OPENCV_DIR}/lib/libopencv_objdetect.so.4.8.1"
            RENAME libopencv_objdetect.so.408
            DESTINATION dependencies
        )
        install(
            FILES
                "${OPENCV_DIR}/lib/libopencv_calib3d.so.4.8.1"
            RENAME libopencv_calib3d.so.408
            DESTINATION dependencies
        )
        install(
            FILES
                "${OPENCV_DIR}/lib/libopencv_features2d.so.4.8.1"
            RENAME libopencv_features2d.so.408
            DESTINATION dependencies
        )
        install(
            FILES
                "${OPENCV_DIR}/lib/libopencv_flann.so.4.8.1"
            RENAME libopencv_flann.so.408
            DESTINATION dependencies
        )
    endif()

    if(UFEEL_ENABLE_SPEECH_TO_TEXT)
        install(
            FILES "${PORTAUDIO_LIBRARY_FILE}"
            RENAME libportaudio.so.2
            DESTINATION dependencies
        )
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
install(DIRECTORY "${OPENCV_DIR}/share/licenses/" DESTINATION licenses)
if(UFEEL_ENABLE_EMOTIONS OR UFEEL_ENABLE_HEART_RATE)
    install(DIRECTORY "${JSON_DIR}/share/licenses/" DESTINATION licenses)
endif()
if(UFEEL_ENABLE_EYE_TRACKING)
    install(DIRECTORY "${TFLITE_DIR}/share/licenses/" DESTINATION licenses)
endif()
if(UFEEL_ENABLE_SPEECH_TO_TEXT)
    install(DIRECTORY "${VOSK_DIR}/share/licenses/" DESTINATION licenses)
    install(FILES "${SUBMODULES_DIR}/portaudio/LICENSE.txt" DESTINATION licenses/portaudio)
endif()
if(UFEEL_ENABLE_HEART_RATE)
    install(FILES "${SUBMODULES_DIR}/cpr/LICENSE" DESTINATION licenses/cpr)
    install(FILES "${UFEEL_DEPS_PREFIX}/share/licenses/curl/COPYING" DESTINATION licenses/curl)
    if(NOT WIN32)
        install(DIRECTORY "${UFEEL_DEPS_PREFIX}/share/licenses/dbus/" DESTINATION licenses/dbus)
    endif()
endif()

add_subdirectory(Adapters)

option(UFEEL_BUILD_TESTS "Build unit tests" ON)

if(UFEEL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# TODO: improve device discovery logic

# TODO: remove the 'k' usage for constants -> find a cleaner solution

# TODO: bundle package back into a Linux/x86_64 subdirectory
