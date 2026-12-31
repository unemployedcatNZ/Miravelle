#pragma once

#include "miravelle/engine/render/Renderer.h"

namespace mv::daynight {

// The day's lighting turned to the given time of day (0 to 1, from worldclock::TimeOfDay): the sun crosses from east to west, the sky warms at dawn and
// dusk, and at night a dim blue moon lights the land.
SceneLighting Apply(const SceneLighting& day, float timeOfDay);

} // namespace mv::daynight
