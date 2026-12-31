#pragma once

// Cooking raw food over a fire.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <glm/glm.hpp>

#include <cstdint>

namespace mv::game {

// Over the fire by the fisherman's hut: each kCookSeconds (quicker at higher Cooking levels) turns one raw fish
// in the bag into a cooked one, until there are none left or they walk away.
inline constexpr float kCookReach = 2.6f;   // from the middle of the fire

inline constexpr float kCookSeconds = 2.6f;
inline constexpr std::int64_t kXpPerCook = 30;

struct Cooking {
    bool active = false;
    float time = 0.0f;
};

// Where to stand to cook, across the fire from Rona.
glm::vec2 CookingSpot();
// Whether there's anything in the bag that can be cooked.
bool HasCookable(const Character& c);
bool StartCooking(const Character& c, Cooking& cook, glm::vec2 position, Events& events);
void UpdateCooking(Character& c, Cooking& cook, glm::vec2 position, float deltaSeconds, Events& events);

} // namespace mv::game
