#pragma once

// The tools a character has to hand, and how their gear looks to others.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Inventory.h"

#include <cstdint>

namespace mv::game {

// An axe in hand (shown on the character).
bool HoldingAxe(const Character& c);
// An axe in hand or in the bag: enough to chop trees with.
bool HasAxe(const Character& c);
// What others see of a character's gear, in a byte: bit 0 helmet, 1 platebody, 2 platelegs (anything in those slots);
// bits 3-4 what's in hand (GearHand).
enum class GearHand : std::uint8_t { Empty = 0, Axe = 1, Pickaxe = 2, Sword = 3 };
std::uint8_t PackGear(const Character& c);

// Bit 5 a cloak; bit 6 the Gravewarden's robes (with bit 0, its hood rather than a helmet); bit 7 a bone staff in hand.
struct ShownGear {
    bool helmet = false, platebody = false, platelegs = false;
    GearHand hand = GearHand::Empty;
    bool cloak = false;
    bool robes = false, hood = false, boneStaff = false;
};

ShownGear UnpackGear(std::uint8_t bits);
// The same for a pickaxe, to mine rocks with.
bool HoldingPickaxe(const Character& c);
bool HasPickaxe(const Character& c);
// Whether the character has a fishing rod (in the bag or on the belt).
bool HasFishingRod(const Character& c);

} // namespace mv::game
