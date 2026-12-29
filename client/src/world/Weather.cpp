#include "world/Weather.h"

#include <algorithm>
#include <cmath>

namespace mv::weather {

Lightning LightningAt(const Forecast& forecast, double now)
{
    if (forecast.kind != Kind::Storm || now < forecast.start) return {};
    // One strike per 15-second interval, offset by 2-10s. The gap is 7-23s.
    const auto interval = static_cast<std::uint32_t>((now - forecast.start) / 15.0);
    std::uint32_t bits = forecast.seed + interval * 0x9e3779b9u;
    bits ^= bits >> 16;
    bits *= 0x85ebca6bu;
    bits ^= bits >> 13;
    const double strike = forecast.start + interval * 15.0 + 2 + (bits % 8001) * .001;
    if (now < strike || forecast.At(strike).storm < .5f) return {};
    const float peak = .55f + ((bits >> 16) % 451) * .001f;
    return {peak * std::max(0.0f, 1.0f - static_cast<float>(now - strike) * 3.5f),
            strike + .6 + ((bits >> 8) % 2401) * .001};
}

} // namespace mv::weather
