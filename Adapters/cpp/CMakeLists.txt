add_subdirectory(UFeel)

if(WIN32)
    set(adapter_platform windows)
elseif(APPLE)
    set(adapter_platform macos)
else()
    set(adapter_platform linux)
endif()

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/UFeel/"
    DESTINATION adapters/cpp/UFeel
    COMPONENT adapters
    EXCLUDE_FROM_ALL
)

install(
    TARGETS ufeel_cpp
    ARCHIVE DESTINATION adapters/cpp/${adapter_platform}/lib
    COMPONENT adapters
    EXCLUDE_FROM_ALL
)
