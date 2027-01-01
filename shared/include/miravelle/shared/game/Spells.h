#pragma once

// The skills each class learns (spells, strikes and songs alike), and the mana they cost.

#include "miravelle/shared/game/Character.h"
#include "miravelle/shared/game/Classes.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace mv::game {

// Two for each class, cast from the action bar. The numbers are sent between client and server: add new ones at the end.
enum class Spell : std::uint8_t {
    None = 0,
    ShadowBlast, RaiseDead,       // Necromancer
    HammerOfDawn, DawnsAegis,     // Paladin
    PiercingNote, SongOfCourage,  // Bard
    CrushingBlow, SweepingSteel,  // Warrior
    AimedShot, SnaringArrow,      // Ranger
    Firebolt, RingOfFrost,        // Wizard
    CleansingLight, MendingLight, // Cleric
};
inline constexpr int kSpellCount = 15; // counting None

// What casting one does (see SpellCasting.cpp).
enum class SpellEffect : std::uint8_t {
    Strike, // hurts the target, and holds it fast if it has a `hold`
    Raise,  // a skeleton rises to fight for you
    Sweep,  // hurts (and may hold) every foe within `radius` that's already in the fight
    Ward,   // soaks up damage worth `power` of your health, for `seconds`
    Mend,   // gives you and friends within `radius` back `power` of their health
    Rally,  // you and friends within `radius` hit harder by `power`, for `seconds`
};

struct SpellDef {
    Spell id = Spell::None;
    CharacterClass taughtTo = CharacterClass::None;
    const char* key = "";   // its icon, and the id the client knows it by
    const char* name = "";
    const char* description = "";
    SpellEffect effect = SpellEffect::Strike;
    int mana = 0;
    float cooldown = 0.0f;  // seconds before it can be cast again
    float range = 0.0f;     // how far the target may be (0: needs none)
    float power = 1.0f;     // Strike and Sweep: this many times SpellDamage; the rest as above
    float radius = 0.0f;
    float seconds = 0.0f;
    float hold = 0.0f;      // whatever it hurts can't move or strike back for this many seconds
    bool NeedsTarget() const { return effect == SpellEffect::Strike; }
};

CharacterClass ClassOf(const Character& c);
const SpellDef& GetSpell(Spell s);
// The spells a character can cast, in the order they go on the action bar.
std::vector<Spell> KnownSpells(const Character& c);
// Mana: none without a class.
int MaxMana(const Character& c);
// What a skill of power 1 does, the least and most.
glm::ivec2 SpellDamage(const Character& c);
// What this one does (Strike and Sweep only).
glm::ivec2 SpellDamage(const Character& c, const SpellDef& spell);
inline constexpr float kGlobalCooldown = 1.5f;     // after any spell, before the next
inline constexpr float kRiseSeconds = 60.0f;       // a raised skeleton crumbles after this
inline constexpr const char* kMinionKind = "risen_skeleton";

} // namespace mv::game
