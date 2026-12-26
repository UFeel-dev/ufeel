option(UFEEL_BUILD_GAZE_RECORDER "Build the gaze recorder, which downloads raylib" OFF)

add_executable(ufeel_gaze_eval Evaluation.cpp main.cpp Recording.cpp)
target_include_directories(ufeel_gaze_eval PRIVATE include)
target_link_libraries(ufeel_gaze_eval PRIVATE ufeel_detection_library ${TFLITE_LINK_LIBRARIES})
set_target_properties(ufeel_gaze_eval PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

if(UFEEL_BUILD_GAZE_RECORDER)
    include(FetchContent)
    FetchContent_Declare(
        raylib
        URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
        URL_HASH SHA256=aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e
        FIND_PACKAGE_ARGS 5.5
    )
    FetchContent_MakeAvailable(raylib)

    add_executable(ufeel_gaze_recorder recorder.cpp Recording.cpp Session.cpp)
    target_include_directories(ufeel_gaze_recorder PRIVATE include)
    target_link_libraries(ufeel_gaze_recorder PRIVATE ufeel_detection_library ${TFLITE_LINK_LIBRARIES} raylib)
    set_target_properties(ufeel_gaze_recorder PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
endif()
