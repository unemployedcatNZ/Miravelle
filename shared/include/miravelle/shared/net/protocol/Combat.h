#pragma once

// Creatures, attacks, spells and loot.

#include "miravelle/shared/game/Combat.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

struct Attack {
    std::uint32_t creature = 0;
};

struct StopAttack {};

struct CastSpell {
    std::uint8_t spell = 0; // game::Spell
    std::uint32_t target = 0;
};

std::vector<std::uint8_t> Encode(const CastSpell& m);
bool Decode(std::span<const std::uint8_t> data, CastSpell& m);

// A creature as everyone sees it.
inline constexpr std::uint16_t kCreatureMoving = 1, kCreatureRooting = 2, kCreatureAttacking = 4, kCreatureDead = 8, kCreatureFighting = 16,
                                 kCreatureLootable = 32, // a corpse you may loot
                                 kCreatureMinion = 64,   // someone's raised minion: not to be fought
                                 kCreatureYours = 128,   // ...and it's yours
                                 kCreatureHeld = 256;    // rooted or frozen by a skill

struct CreatureState {
    std::uint32_t id = 0;
    std::string kind;
    glm::vec2 position{0.0f};
    float yaw = 0.0f;
    std::int32_t health = 0;
    std::uint16_t flags = 0;
};

struct Creatures {
    std::int32_t health = 0, maxHealth = 0; // yours
    std::uint32_t target = 0;              // what you're attacking (0: nothing)
    bool swinging = false;                 // you're in reach and swinging
    std::int32_t mana = 0, maxMana = 0;    // yours (none without a class)
    float globalCooldown = 0.0f;
    std::vector<float> cooldowns;          // seconds left on each spell, by game::Spell
    std::int32_t ward = 0;                 // damage your shield of light will still soak up...
    float wardLeft = 0.0f, rallyLeft = 0.0f; // ...and how much longer it, and a song that lifts you, will last
    std::vector<CreatureState> creatures;
};

std::vector<std::uint8_t> Encode(const Attack& m);
std::vector<std::uint8_t> Encode(const StopAttack& m);
std::vector<std::uint8_t> Encode(const Creatures& m);
bool Decode(std::span<const std::uint8_t> data, Attack& m);
bool Decode(std::span<const std::uint8_t> data, StopAttack& m);
bool Decode(std::span<const std::uint8_t> data, Creatures& m);
// What a fighter sees of a creature world (the server sends this; offline, the client uses it directly).
// What one character is shown: only the creatures they can see.
// `id`: theirs as a Combatant, for which corpses they may loot.
Creatures CreaturesFor(const game::CreatureWorld& world, const game::Fighter& fighter, const game::Character& who, std::uint32_t id);

struct OpenLoot {
    std::uint32_t creature = 0;
};

struct LootContents {
    std::uint32_t creature = 0;
    std::vector<game::LootItem> items;
};

struct TakeLoot {
    std::uint32_t creature = 0;
    std::int16_t index = -1; // -1: everything
};

std::vector<std::uint8_t> Encode(const OpenLoot& m);
bool Decode(std::span<const std::uint8_t> data, OpenLoot& m);
std::vector<std::uint8_t> Encode(const LootContents& m);
bool Decode(std::span<const std::uint8_t> data, LootContents& m);
std::vector<std::uint8_t> Encode(const TakeLoot& m);
bool Decode(std::span<const std::uint8_t> data, TakeLoot& m);

} // namespace mv::net
