#pragma once

// Dreadmere's buildings.

#include "world/props/PropBuilder.h"

namespace mv::wood {

// Dreadmere's town hall (mainland::kDreadmereHall): once the pride of the town, now a great stone shell going to ruin.
// Two tall storeys of dark stone on a plinth, its doors facing up the main street (+Z) behind a portico of columns, one
// of them fallen; a clock tower over the doors, its clock stopped and cracked, its spire broken and leaning; the walls
// crumbling in jagged breaches, windows gaping black, and the back of the roof fallen in to the bare rafters.
void TownHall(PropBuilder& b);

// One of Dreadmere's houses, standing at `g` with its door facing `face`. No two need be alike: one to three storeys
// (the upper ones jutting out over the one below, as old timber houses do), a steep or shallow roof with its ridge
// either across the front or running back from it, walls of pale plaster, dun daub or dark weatherboard, a chimney at
// one end, maybe a dormer in the roof or a lean-to shed against a side. `decaying` lets it go to ruin by degrees:
// windows boarded, plaster fallen from the laths, a hole in the roof, ivy up a corner. Returns where its door is.
glm::vec2 TownHouse(PropBuilder& b, const glm::vec3& g, glm::vec2 face, float w, float d, bool decaying);

} // namespace mv::wood
