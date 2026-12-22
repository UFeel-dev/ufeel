add_library(ufeel_wrapper SHARED
    src/processor.cpp
    src/camera.cpp
    src/emotions.cpp
    src/eye_tracking.cpp
    src/speech_to_text.cpp
    src/heart_rate.cpp
    src/hand_tracking.cpp
    src/body_tracking.cpp
    src/face_recognition.cpp
)

target_compile_definitions(ufeel_wrapper
    PRIVATE
        UFEEL_BUILDING_LIBRARY
        UFEEL_VERSION="${UFEEL_VERSION}"
)

target_include_directories(ufeel_wrapper
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/include"
)

target_link_libraries(ufeel_wrapper
    PRIVATE
        ufeel_detection_library
)

if(TFLITE_LINK_LIBRARIES)
    target_link_libraries(ufeel_wrapper PRIVATE ${TFLITE_LINK_LIBRARIES})
endif()

if(NOT UFEEL_ENABLE_SANITIZERS AND NOT WIN32)
    target_link_options(ufeel_wrapper
        PRIVATE
            "-Wl,--no-undefined"
    )
endif()

set_target_properties(ufeel_wrapper PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    BUILD_RPATH
        "${OPENCV_DIR}/lib;${PORTAUDIO_DIR}/lib"
    INSTALL_RPATH
        "$ORIGIN/dependencies"
    INSTALL_RPATH_USE_LINK_PATH FALSE
)

if(UNIX AND NOT APPLE)
    target_link_options(ufeel_wrapper
        PRIVATE
            "-Wl,--exclude-libs,ALL"
            "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/ufeel.map"
    )
endif()

if(WIN32 AND UFEEL_SPLIT_DEBUG_INFO)
    target_link_options(ufeel_wrapper PRIVATE /DEBUG /OPT:REF /OPT:ICF)
    install(FILES "$<TARGET_PDB_FILE:ufeel_wrapper>" DESTINATION .debug)
endif()

install(
    TARGETS ufeel_wrapper
    LIBRARY DESTINATION .
    RUNTIME DESTINATION .
    ARCHIVE DESTINATION lib
)

install(
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/include/ufeel.h"
    DESTINATION include
)
