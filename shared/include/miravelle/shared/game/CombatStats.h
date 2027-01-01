#pragma once

// How tough a character is, and how hard they hit.

#include "miravelle/shared/game/Character.h"

#include <glm/glm.hpp>

namespace mv::game {

int MaxHealth(const Character& c);
// Gear enchanted by the Guild's wizards (Fennick, in "Preparing for Battle"): it stays with you, whatever you wear.
bool Enchanted(const Character& c);
// What the character is wearing adds up to this (see ItemDef::armour).
int Armour(const Character& c);
// The least and most a character's blow does, with what they're holding.
glm::ivec2 PlayerDamage(const Character& c);

} // namespace mv::game
