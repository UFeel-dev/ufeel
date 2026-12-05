#include "TestHarness/Harness.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>

auto main() -> int
{
    try
    {
        // NOLINTNEXTLINE(concurrency-mt-unsafe): read before any thread starts
        const char* videoPath = std::getenv("UFEEL_VIDEO_PATH");
        Harness harness{UFEEL_PACKAGE_DIR, videoPath == nullptr ? "" : videoPath};
        harness.run();
    }
    catch (const std::exception& error)
    {
        std::cerr << "UFeel test harness: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
