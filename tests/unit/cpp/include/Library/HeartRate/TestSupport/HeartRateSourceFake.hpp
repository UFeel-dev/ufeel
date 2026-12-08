#ifndef LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATESOURCEFAKE_HPP
#define LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATESOURCEFAKE_HPP

#include "HeartRate/HeartRateSource.hpp"

#include <optional>

class HeartRateSourceFake final : public HeartRateSource
{
public:

    explicit HeartRateSourceFake(
        HeartRateResult result, std::optional<double> variability = std::nullopt
    )
        : result_(result)
        , variability_(variability)
    {
    }

    [[nodiscard]] auto read() const -> HeartRateResult override
    {
        return result_;
    }

    [[nodiscard]] auto variability() const -> std::optional<double> override
    {
        return variability_;
    }

private:

    HeartRateResult result_;
    std::optional<double> variability_;
};

#endif // LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATESOURCEFAKE_HPP
