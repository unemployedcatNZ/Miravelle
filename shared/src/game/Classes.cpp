#include "miravelle/shared/game/Classes.h"

// The classes' names, as players and as files know them.
namespace mv::game {

namespace {

struct Names {
    const char* name;
    const char* key;
};

// In CharacterClass order.
constexpr Names kNames[kClassCount] = {
    {"None", ""},
    {"Necromancer", "necromancer"},
    {"Paladin", "paladin"},
    {"Bard", "bard"},
    {"Warrior", "warrior"},
    {"Ranger", "ranger"},
    {"Wizard", "wizard"},
    {"Cleric", "cleric"},
};

const Names& NamesOf(CharacterClass k)
{
    const auto i = static_cast<std::size_t>(k);
    return kNames[i < std::size(kNames) ? i : 0];
}

} // namespace

const char* ClassName(CharacterClass k) { return NamesOf(k).name; }

const char* ClassKey(CharacterClass k) { return NamesOf(k).key; }

CharacterClass ClassFromKey(const std::string& key)
{
    for (const CharacterClass k : AllClasses()) {
        if (key == ClassKey(k)) return k;
    }
    return CharacterClass::None;
}

const std::array<CharacterClass, kClassCount - 1>& AllClasses()
{
    static constexpr std::array<CharacterClass, kClassCount - 1> kAll{CharacterClass::Paladin, CharacterClass::Bard, CharacterClass::Warrior,
        CharacterClass::Ranger, CharacterClass::Wizard, CharacterClass::Cleric, CharacterClass::Necromancer};
    return kAll;
}

} // namespace mv::game
