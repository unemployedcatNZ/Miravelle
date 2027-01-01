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
// What's in hand, of the things with a look of their own. A class's blade (a sword or hammer) is held as a sword is.
enum class GearHand : std::uint8_t { Empty = 0, Axe = 1, Pickaxe = 2, Sword = 3 };

// What others see of a character's gear: plain things, or pieces of a class's outfit (None: not one).
struct ShownGear {
    bool helmet = false, platebody = false, platelegs = false, cloak = false; // the plain kind
    GearHand hand = GearHand::Empty;
    CharacterClass head = CharacterClass::None, chest = CharacterClass::None, legs = CharacterClass::None, back = CharacterClass::None,
                   weapon = CharacterClass::None;
};

ShownGear GearShown(const Character& c);
// The same, packed small to send and to keep.
using PackedGear = std::uint32_t;
PackedGear PackGear(const Character& c);
ShownGear UnpackGear(PackedGear bits);
// A pickaxe, to mine rocks with.
bool HoldingPickaxe(const Character& c);
bool HasPickaxe(const Character& c);
// Whether the character has a fishing rod (in the bag or on the belt).
bool HasFishingRod(const Character& c);

} // namespace mv::game
