find_program(DOTNET_EXECUTABLE dotnet REQUIRED)

set(csharp_output "${CMAKE_CURRENT_BINARY_DIR}/lib")

add_custom_target(ufeel_csharp ALL
    COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_CURRENT_SOURCE_DIR}/UFeel.Core/UFeel.Core.csproj"
        --configuration Release --nologo
        --artifacts-path "${CMAKE_CURRENT_BINARY_DIR}/artifacts"
        --output "${csharp_output}"
    BYPRODUCTS "${csharp_output}/UFeel.Core.dll" "${csharp_output}/UFeel.Core.xml"
    COMMENT "Building the C# adapter"
    VERBATIM
)

install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/UFeel.Core/"
    DESTINATION adapters/csharp/UFeel.Core
    COMPONENT adapters
    EXCLUDE_FROM_ALL
    PATTERN "bin" EXCLUDE
    PATTERN "obj" EXCLUDE
    PATTERN "*.csproj" EXCLUDE
)

install(
    FILES "${csharp_output}/UFeel.Core.dll" "${csharp_output}/UFeel.Core.xml"
    DESTINATION adapters/csharp/lib
    COMPONENT adapters
    EXCLUDE_FROM_ALL
)
