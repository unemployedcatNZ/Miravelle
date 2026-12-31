#pragma once

// Chopping trees and mining rocks.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"
#include "miravelle/shared/game/Trees.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <random>

namespace mv::game {

inline constexpr float kChopReach = 1.3f;      // beyond the trunk: close enough to start chopping
inline constexpr float kChopLeaveReach = 2.0f; // beyond the trunk: walking further stops you
inline constexpr float kChopSeconds = 1.2f;    // one swing of the axe
inline constexpr float kBlowFraction = 0.7f;   // the blow lands this far through a swing
inline constexpr int kMaxBlows = 6;            // no tree takes more
inline constexpr std::int64_t kXpPerLog = 25;
inline constexpr std::int64_t kXpPerStone = 20;

// A character working at a tree.
struct Chopping {
    int tree = -1; // -1: not chopping
    float time = 0.0f;
    int blows = 0;
};

// Starts chopping (or mining, for a rock), if the character has the tool and is standing at it. Otherwise explains why not.
bool StartChopping(const Character& c, Chopping& chop, const TreeField& trees, std::uint32_t tree, glm::vec2 position, Events& events);

// Swings away. Each blow may fell the tree (more likely at higher Lumbering levels), which gives logs and XP.
// Events for the woodcutter go to `own`; things everyone nearby should see (the tree falling) go to `world`.
void UpdateChopping(Character& c, Chopping& chop, TreeField& trees, glm::vec2 position, float deltaSeconds, std::mt19937& random,
    Events& own, Events& world);

} // namespace mv::game
