#pragma once

// Fishing at the lake.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <random>

namespace mv::game {

// Cast from the lake's bank or the end of the jetty, with a fishing rod in the bag. Each kFishSeconds there's a
// chance of a bite (better at higher Fishing levels), and each fish caught is a Raw Trout and some Fishing XP.
inline constexpr float kFishSeconds = 3.0f;

inline constexpr std::int64_t kXpPerFish = 30;

struct Fishing {
    bool active = false;
    float time = 0.0f;
};

// Whether someone standing here is at the water's edge on the open bank (not on or by the jetty).
bool AtFishingWater(glm::vec2 position);
// Where to stand on the bank to fish toward `from` (a point on the water, or where they are), clear of the jetty.
glm::vec2 FishingSpotNear(glm::vec2 from);
// Starts fishing, if the character knows how, has a rod and is at the water. Otherwise explains why not.
bool StartFishing(const Character& c, Fishing& fish, glm::vec2 position, Events& events);
// Waits for bites; stops when they walk away or the bag is full.
void UpdateFishing(Character& c, Fishing& fish, glm::vec2 position, float deltaSeconds, std::mt19937& random, Events& events);

} // namespace mv::game
