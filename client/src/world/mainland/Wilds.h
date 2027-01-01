#pragma once

// The wild country between the mainland's old headlands (see MainlandWilds.h): one builder for each stretch of it. Each
// draws random numbers of its own, so none moves anything else.

#include "world/props/PropBuilder.h"

#include <glm/glm.hpp>

#include <vector>

namespace mv::wilds {

// All of it, the signposts where its roads meet the old ones included. Returns where steam should rise.
std::vector<glm::vec3> Build(PropBuilder& b);

// Whether scenery growing here, on the old land, would stand in one of the new roads (`margin` more metres round it).
bool Clears(glm::vec2 p, float margin);

// The Dawn Downs: a beacon and a ring of beeches on the highest down, a shepherd's hut and fold, hawthorns and poppies.
void Downs(PropBuilder& b);
// The Emberwood: red, gold and copper trees, and the Ember Oak, hung with lanterns, in a glade by the road.
void Emberwood(PropBuilder& b);
// The Redstone Reach: pillars and arches of banded rock, cactus and thorn, and the bones of a dragon.
void Redstone(PropBuilder& b);
// The Toadstool Ring: toadstools as big as houses, their undersides faintly aglow.
void Toadstools(PropBuilder& b);
// The Steaming Steps: turquoise pools down a pale hill, benches by them. Returns where steam should rise.
std::vector<glm::vec3> SteamingSteps(PropBuilder& b);
// The Stormcrown: firs thinning out up the mountains, cairns along the stair, and the lookout at the top of it.
void Stormcrown(PropBuilder& b);
// Silvermere: willows and reeds round the lake, a jetty and boats, and stepping stones out to the islet.
void Silvermere(PropBuilder& b);
// The Lavender Vale: the crops in their rows, and the farmstead with its beehives.
void LavenderVale(PropBuilder& b);
// The Giant's Organ: pipes of black basalt along the west coast.
void GiantsOrgan(PropBuilder& b);

} // namespace mv::wilds
