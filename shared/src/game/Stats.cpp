#include "miravelle/shared/game/Stats.h"

namespace mv::game {

namespace {

// How many points ten levels bring.
Stats Growth(CharacterClass kind)
{
    using C = CharacterClass;
    //                                Str Agi Int Spi Sta
    switch (kind) {
    case C::Necromancer: return {{{5, 5, 13, 12, 10}}};
    case C::Paladin: return {{{12, 5, 5, 11, 12}}};
    case C::Bard: return {{{5, 6, 12, 12, 10}}};
    case C::Warrior: return {{{13, 8, 5, 6, 13}}};
    case C::Ranger: return {{{6, 13, 6, 9, 11}}};
    case C::Wizard: return {{{5, 5, 14, 11, 10}}};
    case C::Cleric: return {{{5, 5, 11, 13, 11}}};
    default: return {{{10, 10, 10, 10, 10}}}; // no class yet: a little of everything
    }
}

} // namespace

const char* StatName(Stat s)
{
    switch (s) {
    case Stat::Strength: return "Strength";
    case Stat::Agility: return "Agility";
    case Stat::Intellect: return "Intellect";
    case Stat::Spirit: return "Spirit";
    case Stat::Stamina: return "Stamina";
    case Stat::Count: break;
    }
    return "";
}

const char* StatKey(Stat s)
{
    switch (s) {
    case Stat::Strength: return "strength";
    case Stat::Agility: return "agility";
    case Stat::Intellect: return "intellect";
    case Stat::Spirit: return "spirit";
    case Stat::Stamina: return "stamina";
    case Stat::Count: break;
    }
    return "";
}

const char* StatDescription(Stat s)
{
    switch (s) {
    case Stat::Strength: return "Your blows land harder (by Strength or Agility, whichever is higher). Powers the skills of Warriors and Paladins.";
    case Stat::Agility: return "Your blows land harder (by Strength or Agility, whichever is higher). Powers the skills of Rangers.";
    case Stat::Intellect: return "Gives you more mana. Powers the spells of Wizards, Necromancers, Clerics and Bards.";
    case Stat::Spirit: return "Your mana comes back sooner. Powers healing, shields of light and songs.";
    case Stat::Stamina: return "Gives you more health.";
    case Stat::Count: break;
    }
    return "";
}

Stats& Stats::operator+=(const Stats& other)
{
    for (std::size_t i = 0; i < values.size(); ++i) values[i] += other.values[i];
    return *this;
}

Stats BaseStats(CharacterClass kind, int level)
{
    Stats stats = Growth(kind);
    for (int& v : stats.values) v = kStartingStat + v * (level - 1) / 10;
    return stats;
}

} // namespace mv::game
