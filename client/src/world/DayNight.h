#pragma once

#include "miravelle/engine/render/Renderer.h"

namespace mv::daynight {

// One day in Miravelle lasts this many real seconds. Everyone shares the same clock (it comes from real time), so
// all players see the same sky.
constexpr double kDaySeconds = 48.0 * 60.0;

// The time of day from 0 to 1: 0 is midnight, 0.25 sunrise, 0.5 noon, 0.75 sunset.
float TimeOfDay();

// The day's lighting turned to the given time of day: the sun crosses from east to west, the sky warms at dawn and
// dusk, and at night a dim blue moon lights the land.
SceneLighting Apply(const SceneLighting& day, float timeOfDay);

} // namespace mv::daynight
