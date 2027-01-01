#pragma once

// The Whisperwood, south of Kingsreach, and the Heroes' Guild hidden at the far end of its trail (see
// mainland::kWoods, kTrail and kGuild for where they are).

#include "world/props/PropBuilder.h"

namespace mv::wood {

// The forest: old pines, broadleaves and great ancient trees, ferns and mossy stones, glowing fungus and wisps drifting
// in the shade; along the trail, runestones, crystal lamps and carved arches where it enters the wood and the clearing.
void Whisperwood(PropBuilder& b);

// The Heroes' Guild in its clearing: a ring of rune-carved standing stones with a gate on the trail, a flagged court
// about a pool with a great floating crystal, the guild hall (open-fronted, a dais and throne within, a spire crowned
// with light), the wizards' tower and their rune circle, the necromancers' black tower and obelisk, the warriors'
// sparring ring, the archers' butts, and the bards' fire.
void HeroesGuild(PropBuilder& b);

// The Gloamhollow, east of the Guild (mainland::kHollow): an ashen bowl ringed by dead black trees, where dark wizards
// keep a ritual circle of black obelisks about an altar and a floating shard of shadow; violet braziers, their tents,
// a cracked arch where the eastern trail comes in, and crystal lamps along that trail as far as the Guild's light goes.
void Gloamhollow(PropBuilder& b);

// Thornfield Farm, west of the Guild (mainland::kFarm): a farmstead on its own headland, burning, the dead in its
// yard. Lanterns light the western trail out of the Guild, giving way to broken fences and scorched ground near the
// farm; there the farmhouse and barn are ablaze, haystacks burn, and a charred cart lies overturned at the gate.
// Returns where smoke should rise.
std::vector<glm::vec3> ThornfieldFarm(PropBuilder& b);

// The Dreadwood, south of Thornfield (mainland::kDreadwood): a vast dark forest of black, twisted trees, tall pines
// and dead ones, fog lying in its hollows, nameless graves and red eyes in the undergrowth; old iron lamps, few still
// lit, along the trail down from the farm.
void Dreadwood(PropBuilder& b);

// Dreadmere, the gloomy town at the Dreadwood's heart (mainland::kDreadmere): a timber gate, a cobbled square with a
// well, gallows and a weathered statue, dark houses crowding four streets, iron lamps burning yellow-green, and a
// chapel with its fenced graveyard in the east.
void Dreadmere(PropBuilder& b);

} // namespace mv::wood
