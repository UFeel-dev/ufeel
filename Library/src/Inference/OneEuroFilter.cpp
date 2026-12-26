#include "Inference/OneEuroFilter.hpp"

#include <cmath>
#include <numbers>

namespace
{

[[nodiscard]] auto smoothingFactor(
    float cutoff, float seconds
) -> float
{
    float const timeConstant = 1.0F / (2.0F * std::numbers::pi_v<float> * cutoff);
    return 1.0F / (1.0F + (timeConstant / seconds));
}

} // namespace

ufeel::internal::OneEuroFilter::OneEuroFilter(
    float minimumCutoff, float beta, float derivativeCutoff
)
    : minimumCutoff_(minimumCutoff)
    , beta_(beta)
    , derivativeCutoff_(derivativeCutoff)
{
}

auto ufeel::internal::OneEuroFilter::filter(
    float value, float seconds, float valueScale
) -> float
{
    if (!value_)
    {
        value_ = value;
        rawValue_ = value;
        derivative_ = 0.0F;
        return value;
    }
    if (!(seconds > 0.0F))
    {
        return *value_;
    }

    float const speed = (value - rawValue_) * valueScale / seconds;
    rawValue_ = value;
    derivative_ += smoothingFactor(derivativeCutoff_, seconds) * (speed - derivative_);
    float const cutoff = minimumCutoff_ + (beta_ * std::abs(derivative_));
    *value_ += smoothingFactor(cutoff, seconds) * (value - *value_);
    return *value_;
}

void ufeel::internal::OneEuroFilter::reset()
{
    value_.reset();
    derivative_ = 0.0F;
}
