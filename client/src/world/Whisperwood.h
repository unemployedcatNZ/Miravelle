#pragma once

// The Whisperwood, south of Kingsreach, and the Heroes' Guild hidden at the far end of its trail (see
// mainland::kWoods, kTrail and kGuild for where they are).

#include "PropBuilder.h"

namespace mv::wood {

// The forest: old pines, broadleaves and great ancient trees, ferns and mossy stones, glowing fungus and wisps drifting
// in the shade; along the trail, runestones, crystal lamps and carved arches where it enters the wood and the clearing.
void Whisperwood(PropBuilder& b);

// The Heroes' Guild in its clearing: a ring of rune-carved standing stones with a gate on the trail, a flagged court
// about a pool with a great floating crystal, the guild hall (open-fronted, a dais and throne within, a spire crowned
// with light), the mages' tower and their rune circle, the necromancers' black tower and obelisk, the warriors'
// sparring ring, the archers' butts, and the bards' fire.
void HeroesGuild(PropBuilder& b);

} // namespace mv::wood
