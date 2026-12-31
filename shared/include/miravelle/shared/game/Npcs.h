#pragma once

// The people of both lands: who they are, where they stand, and who is there for a given character.

#include "miravelle/shared/game/Character.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace mv::game {

struct NpcDef {
    std::string id;
    std::string name;
    glm::vec2 position; // XZ
    float restingYaw;   // radians, 0 faces +Z
    int level = 1;      // shown in their frame when selected
    float scale = 1.0f; // how big they're drawn (and how far round their body reaches)
    std::string appearsWith; // a quest: they're only there once it's been taken (empty: always there)
    std::string goneWith;    // a quest: they're gone once it's been taken (the Goblin General, who you then fight)
    std::string diesWith;    // a quest: once it's been taken, only their body is left where they stood
    std::string awayDuring;  // a quest: they step away while it's under way and not yet ready to hand in (Sir Aldwin,
                             // who meets you in the sparring ring instead)
    // How someone without a look of their own is drawn (the villagers of Brightwater): words the client reads,
    // such as "female apron", "guard beard", "child", or what they're busy with ("cook", "smith", "chop").
    std::string look;
};

const std::vector<NpcDef>& TutorialNpcs();
const NpcDef* FindNpc(const std::string& id);
// Whether this character can see (and talk to) them now.
bool NpcPresent(const Character& c, const std::string& id);
// Whether only their body is left, for this character (see NpcDef::diesWith).
bool NpcDead(const Character& c, const std::string& id);

} // namespace mv::game
