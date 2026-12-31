#pragma once

// Smelting stone into bars.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <glm/glm.hpp>

namespace mv::game {

// The castle's smelter, in the courtyard's south-east corner. Stone goes in, Stone Bars come out.
inline constexpr glm::vec2 kSmelterPosition{24.5f, -24.5f};

inline constexpr float kSmelterRadius = 1.3f;
inline constexpr float kSmeltReach = 1.5f;     // beyond the smelter's edge: close enough to use it
inline constexpr float kSmeltSeconds = 2.4f;   // one stone into one bar

struct Smelting {
    bool active = false;
    float time = 0.0f;
};

// Starts feeding the smelter, if the character has stone and is standing at it. Otherwise explains why not.
bool StartSmelting(const Character& c, Smelting& smelt, glm::vec2 position, Events& events);
// Each kSmeltSeconds turns one Stone into a Stone Bar, until the stone runs out or they walk off.
void UpdateSmelting(Character& c, Smelting& smelt, glm::vec2 position, float deltaSeconds, Events& events);

} // namespace mv::game
