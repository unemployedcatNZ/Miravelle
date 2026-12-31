#pragma once

// Classes, the mana they bring and the spells they cast.

#include "miravelle/shared/game/Character.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace mv::game {

// A character takes up a class by finishing the quest that teaches it (for now there's one: Morrigan teaches
// Necromancy at the end of "Choosing a Path"). A class brings mana and spells, cast from the action bar.
enum class CharacterClass : std::uint8_t { None = 0, Necromancer = 1 };
CharacterClass ClassOf(const Character& c);
const char* ClassName(CharacterClass k);

enum class Spell : std::uint8_t { None = 0, ShadowBlast = 1, RaiseDead = 2 };
inline constexpr int kSpellCount = 3; // counting None

struct SpellDef {
    Spell id = Spell::None;
    const char* key = "";   // its icon, and the id the client knows it by
    const char* name = "";
    const char* description = "";
    int mana = 0;
    float cooldown = 0.0f;  // seconds before it can be cast again
    float range = 0.0f;     // how far the target may be (0: needs none)
    bool needsTarget = false;
};

const SpellDef& GetSpell(Spell s);
// The spells a character can cast, in the order they go on the action bar.
std::vector<Spell> KnownSpells(const Character& c);
// Mana: none without a class.
int MaxMana(const Character& c);
// What a Shadow Blast does, the least and most.
glm::ivec2 SpellDamage(const Character& c);
inline constexpr float kGlobalCooldown = 1.5f;     // after any spell, before the next
inline constexpr float kRiseSeconds = 60.0f;       // a raised skeleton crumbles after this
inline constexpr const char* kMinionKind = "risen_skeleton";

} // namespace mv::game
