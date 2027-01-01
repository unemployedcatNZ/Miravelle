#pragma once

// The five numbers a character is made of. They grow with level, faster for the ones a class lives by, and gear adds
// to them. Everything a character does in a fight is worked out from them (see CombatStats.h and Spells.h).

#include "miravelle/shared/game/Classes.h"

#include <array>
#include <cstdint>
#include <string>

namespace mv::game {

enum class Stat : std::uint8_t {
    Strength,  // harder blows, and the skills of Warriors and Paladins
    Agility,   // harder blows, and the skills of Rangers
    Intellect, // stronger spells, and more mana
    Spirit,    // stronger healing, shields and songs, and mana that comes back sooner
    Stamina,   // more health
    Count,
};
inline constexpr int kStatCount = static_cast<int>(Stat::Count);
const char* StatName(Stat s);        // "Strength"
const char* StatKey(Stat s);         // "strength", as items' files write it
const char* StatDescription(Stat s); // what it's good for, for the Character window

struct Stats {
    std::array<int, kStatCount> values{};
    int& operator[](Stat s) { return values[static_cast<std::size_t>(s)]; }
    int operator[](Stat s) const { return values[static_cast<std::size_t>(s)]; }
    Stats& operator+=(const Stats& other);
    bool operator==(const Stats&) const = default;
    bool Any() const { return *this != Stats{}; }
};

// Every stat starts at this, at level 1.
inline constexpr int kStartingStat = 10;
// What a character of this class and level has before any gear.
Stats BaseStats(CharacterClass kind, int level);

} // namespace mv::game
