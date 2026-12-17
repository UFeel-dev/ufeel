#ifndef LIBRARY_TESTSUPPORT_ENVIRONMENTVARIABLE_HPP
#define LIBRARY_TESTSUPPORT_ENVIRONMENTVARIABLE_HPP

#include <cstdlib>
#include <optional>
#include <stdlib.h> // NOLINT(modernize-deprecated-headers): setenv and unsetenv are not in <cstdlib>
#include <string>
#include <utility>

class EnvironmentVariable
{
public:

    EnvironmentVariable(
        std::string name, const std::string& value
    )
        : name_(std::move(name))
    {
        if (const char* previous = std::getenv(name_.c_str())) // NOLINT(concurrency-mt-unsafe)
        {
            previous_ = previous;
        }
        setenv(name_.c_str(), value.c_str(), 1); // NOLINT(concurrency-mt-unsafe)
    }

    EnvironmentVariable(const EnvironmentVariable&) = delete;
    EnvironmentVariable(EnvironmentVariable&&) = delete;
    auto operator=(const EnvironmentVariable&) -> EnvironmentVariable& = delete;
    auto operator=(EnvironmentVariable&&) -> EnvironmentVariable& = delete;

    ~EnvironmentVariable()
    {
        if (previous_)
        {
            setenv(name_.c_str(), previous_->c_str(), 1); // NOLINT(concurrency-mt-unsafe)
        }
        else
        {
            unsetenv(name_.c_str()); // NOLINT(concurrency-mt-unsafe)
        }
    }

private:

    std::string name_;
    std::optional<std::string> previous_;
};

#endif // LIBRARY_TESTSUPPORT_ENVIRONMENTVARIABLE_HPP
