#ifndef INFERENCE_ONEEUROFILTER_HPP
#define INFERENCE_ONEEUROFILTER_HPP

#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace ufeel::internal
{

class OneEuroFilter
{
public:

    OneEuroFilter(float minimumCutoff, float beta, float derivativeCutoff);

    [[nodiscard]] auto filter(float value, float seconds, float valueScale = 1.0F) -> float;
    void reset();

private:

    float minimumCutoff_;
    float beta_;
    float derivativeCutoff_;
    std::optional<float> value_;
    float rawValue_ = 0.0F;
    float derivative_ = 0.0F;
};

template <std::size_t Points> class PointSmoother
{
public:

    PointSmoother(
        float minimumCutoff, float beta
    )
        : filters_(makeFilters(minimumCutoff, beta, std::make_index_sequence<Points * 3>()))
    {
    }

    void smooth(
        std::array<cv::Point3f, Points>& points, float seconds, float valueScale = 1.0F
    )
    {
        for (std::size_t index = 0; index < Points; ++index)
        {
            auto& point = points.at(index);
            point.x = filters_.at(index * 3).filter(point.x, seconds, valueScale);
            point.y = filters_.at((index * 3) + 1).filter(point.y, seconds, valueScale);
            point.z = filters_.at((index * 3) + 2).filter(point.z, seconds, valueScale);
        }
    }

    void reset()
    {
        for (auto& filter : filters_)
        {
            filter.reset();
        }
    }

private:

    template <std::size_t... Indices>
    [[nodiscard]] static auto makeFilters(
        float minimumCutoff, float beta, std::index_sequence<Indices...> /*indices*/
    ) -> std::array<OneEuroFilter, sizeof...(Indices)>
    {
        return {((void)Indices, OneEuroFilter(minimumCutoff, beta, 1.0F))...};
    }

    std::array<OneEuroFilter, Points * 3> filters_;
};

} // namespace ufeel::internal

#endif // INFERENCE_ONEEUROFILTER_HPP
