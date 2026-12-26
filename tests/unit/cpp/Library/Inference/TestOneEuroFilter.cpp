#include "Inference/OneEuroFilter.hpp"

#include <cmath>
#include <gtest/gtest.h>

using ufeel::internal::OneEuroFilter;

namespace
{

constexpr float FRAME_SECONDS = 1.0F / 30.0F;

} // namespace

TEST(
    OneEuroFilterTest, StartsOnTheFirstValue
)
{
    OneEuroFilter filter(1.0F, 0.0F, 1.0F);

    EXPECT_FLOAT_EQ(filter.filter(3.0F, FRAME_SECONDS), 3.0F);
    EXPECT_FLOAT_EQ(filter.filter(9.0F, 0.0F), 3.0F);

    filter.reset();
    EXPECT_FLOAT_EQ(filter.filter(5.0F, FRAME_SECONDS), 5.0F);
}

TEST(
    OneEuroFilterTest, SmoothsJitterAtRest
)
{
    OneEuroFilter filter(0.05F, 80.0F, 1.0F);
    float rawSpread = 0.0F;
    float filteredSpread = 0.0F;
    static_cast<void>(filter.filter(0.0F, FRAME_SECONDS, 1.0F / 160.0F));
    for (int frame = 1; frame < 120; ++frame)
    {
        float const raw = std::sin(static_cast<float>(frame) * 2.4F) * 0.5F;
        float const filtered = filter.filter(raw, FRAME_SECONDS, 1.0F / 160.0F);
        rawSpread += std::abs(raw);
        filteredSpread += std::abs(filtered);
    }

    EXPECT_LT(filteredSpread, rawSpread * 0.5F);
}

TEST(
    OneEuroFilterTest, FollowsFastMotion
)
{
    OneEuroFilter filter(0.05F, 80.0F, 1.0F);
    float value = 0.0F;
    static_cast<void>(filter.filter(value, FRAME_SECONDS, 0.01F));
    float filtered = 0.0F;
    for (int frame = 0; frame < 10; ++frame)
    {
        value += 20.0F;
        filtered = filter.filter(value, FRAME_SECONDS, 0.01F);
    }

    EXPECT_GT(filtered, value - 40.0F);
}
