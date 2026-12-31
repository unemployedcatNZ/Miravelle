#pragma once

// Things in the world that can be looked at closely.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Events.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace mv::game {

// Something in the world you can look at closely (click it, and walk up to it): the hero's statue at the guild.
struct Examinable {
    std::string id;
    std::string name;     // shown when you point at it: "Examine <name>"
    glm::vec2 position;   // XZ, its middle
    float radius;         // how far its body reaches out (for pointing at it)
    float height;         // how tall it stands, from the ground
    glm::vec2 standAt;    // where to walk to, to look at it
    std::string text;     // what you see
    std::string bodyOf;   // an NPC: it's their body, only there once they've died (empty: always there)
};

const std::vector<Examinable>& Examinables();
const Examinable* FindExaminable(const std::string& id);
// Whether it's there to be examined, for this character.
bool CanExamine(const Character& c, const Examinable& e);
inline constexpr float kExamineReach = 4.5f; // from its middle
// Looks at it, if close enough: says what you see, and ticks off any quest objective to examine it.
// Returns true if a quest objective was done by it.
bool Examine(Character& c, const std::string& id, glm::vec2 position, Events& events);

} // namespace mv::game
