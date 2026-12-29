#pragma once

#include "miravelle/shared/world/Weather.h"

namespace mv::weather {

// Flash and thunder use the same timeline for every client, including late joins.
struct Lightning {
    float brightness = 0;
    double thunderAt = -1;
};
Lightning LightningAt(const Forecast& forecast, double now);

} // namespace mv::weather
