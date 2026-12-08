install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/UFeel.Core/"
    DESTINATION adapters/csharp/UFeel.Core
    COMPONENT adapters
    EXCLUDE_FROM_ALL
    PATTERN "bin" EXCLUDE
    PATTERN "obj" EXCLUDE
    PATTERN "*.csproj" EXCLUDE
)
