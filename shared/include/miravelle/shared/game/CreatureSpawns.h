#pragma once

// Where the creatures of the world live.

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace mv::game {

// Where creatures of a kind live: they're born and wander inside this rectangle, and fight inside it or close by.
struct CreatureSpawn {
    std::string creature; // id in creatures/
    glm::vec2 center;
    glm::vec2 halfSize;
    int count = 1;
    std::string requiresQuest; // only seen (and fought) by characters who have finished this quest; empty: everyone
    // Only seen while this quest is under way and its kill isn't done yet (a one-off foe, like the Goblin General).
    // Once you've killed it you still see its corpse to loot, but not the next one that comes back for someone else.
    std::string duringQuest;
    float turn = 0.0f;     // the rectangle turned about its centre (radians; its x axis then points along (cos, sin))
    glm::vec2 chase{0.0f}; // how far past its edges (along x and z) they'll go after someone

    // The nearest place to p inside the rectangle, or within reach of a chase.
    glm::vec2 Nearest(glm::vec2 p, bool chasing) const;
    glm::vec2 At(glm::vec2 local) const; // from the rectangle's own frame
};

const std::vector<CreatureSpawn>& TutorialSpawns();

} // namespace mv::game
