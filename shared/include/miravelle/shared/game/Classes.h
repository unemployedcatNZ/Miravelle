#pragma once

// The classes a character can take up, each taught by the hero who leads that order of the Heroes' Guild.

#include <array>
#include <cstdint>
#include <string>

namespace mv::game {

// Chosen at the end of "Choosing a Path", by whichever trainer it's handed in to (see QuestPath in Content.h).
// The numbers are sent between client and server, so add new ones at the end.
enum class CharacterClass : std::uint8_t { None = 0, Necromancer = 1, Paladin = 2, Bard = 3, Warrior = 4, Ranger = 5, Wizard = 6, Cleric = 7 };
inline constexpr int kClassCount = 8; // counting None

// "Paladin"; "None" without one.
const char* ClassName(CharacterClass k);
// What saves and content files call it: "paladin"; empty without one.
const char* ClassKey(CharacterClass k);
// None for a name that isn't a class.
CharacterClass ClassFromKey(const std::string& key);
// Every class there is to choose, in the order the Guild lists them.
const std::array<CharacterClass, kClassCount - 1>& AllClasses();

} // namespace mv::game
