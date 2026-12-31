#pragma once

// Items a player has dropped, and picking them back up.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace mv::game {

// Something a player dropped. Only they see it, and it lasts kLifetime seconds before it's gone for good.
struct GroundItem {
    std::uint32_t id = 0;
    std::string item;
    int count = 1;
    glm::vec3 position{0.0f};
    float age = 0.0f;
};

struct GroundItems {
    std::vector<GroundItem> items;
    std::uint32_t nextId = 1;
    static constexpr float kLifetime = 300.0f;
    static constexpr std::size_t kMax = 40; // the oldest goes when there are more
    const GroundItem* Find(std::uint32_t id) const;
    // Ages them; true if any vanished.
    bool Update(float deltaSeconds);
};

inline constexpr float kPickUpReach = 1.6f;

// Puts everything in this bag slot (the whole stack) on the ground at `at`. False if the slot is empty.
bool DropItem(Character& c, int bagSlot, glm::vec3 at, GroundItems& ground, Events& events);
// Picks a dropped item back up, if the character is close enough and has room. True if the ground changed.
bool PickUp(Character& c, GroundItems& ground, std::uint32_t id, glm::vec2 position, Events& events);

} // namespace mv::game
