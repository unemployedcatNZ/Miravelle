#pragma once

// How tough a character is, and how hard they hit: all of it from their stats and what they're wearing.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Stats.h"

#include <glm/glm.hpp>

namespace mv::game {

// Their class and level, and everything they're wearing and holding.
Stats StatsOf(const Character& c);
// From Stamina, and a little with every level.
int MaxHealth(const Character& c);
// Gear enchanted by the Guild's wizards (Fennick, in "Preparing for Battle"): it stays with you, whatever you wear.
bool Enchanted(const Character& c);
// What the character is wearing adds up to this (see ItemDef::armour).
int Armour(const Character& c);
// The least and most a character's blow does, with what they're holding: helped by Strength or Agility, whichever is higher.
glm::ivec2 PlayerDamage(const Character& c);

} // namespace mv::game
