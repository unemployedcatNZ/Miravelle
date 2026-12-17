#pragma once

// Fighting: creatures that wander their patch of the world, and characters who attack them.
//
// You pick a creature and attack it. While you're within reach you swing every kPlayerAttackSeconds; each blow
// does your weapon's damage. Creatures that fight back chase you (but never leave their patch) and hit you every
// attackSeconds. A creature that dies gives its XP and loot to whoever killed it and comes back after a while; a
// character that dies wakes up at the start with full health. Health comes back slowly out of combat.
//
// The rules are the same on the server and offline in the client: the server runs them for everyone.

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace mv::game {

// Where creatures of a kind live: they're born, wander and fight inside this rectangle.
struct CreatureSpawn {
    std::string creature; // id in creatures/
    glm::vec2 center;
    glm::vec2 halfSize;
    int count = 1;
    std::string requiresQuest; // only seen (and fought) by characters who have finished this quest; empty: everyone
    // Only seen while this quest is under way and its kill isn't done yet (a one-off foe, like the Goblin General).
    // Once you've killed it you still see its corpse to loot, but not the next one that comes back for someone else.
    std::string duringQuest;
};
const std::vector<CreatureSpawn>& TutorialSpawns();

inline constexpr float kPlayerAttackSeconds = 2.4f;
inline constexpr float kMeleeReach = 2.0f;        // centre to centre: close enough to hit (or be hit)
inline constexpr float kGiveUpDistance = 30.0f;   // walking this far from your target stops the attack
inline constexpr float kOutOfCombatSeconds = 6.0f; // then health starts to come back
inline constexpr float kCreatureRadius = 0.55f;
inline constexpr float kLootReach = 2.6f; // how close you must stand to a corpse to loot it

// Something left on a corpse to be looted.
struct LootItem {
    std::string item; // "coins" goes into the coin pouch
    int count = 1;
};

int MaxHealth(const Character& c);
// What the character is wearing adds up to this (see ItemDef::armour).
int Armour(const Character& c);
// The least and most a character's blow does, with what they're holding.
glm::ivec2 PlayerDamage(const Character& c);

// A character's side of a fight.
struct Fighter {
    std::uint32_t target = 0; // creature being attacked; 0: none
    float swing = 0.0f;       // seconds into the current swing
    bool swinging = false;    // in reach and attacking (for the animation)
    int health = 0;
    int maxHealth = 0;
    float sinceCombat = 1000.0f; // seconds since hitting or being hit
    float regen = 0.0f;
};

struct Creature {
    enum class State : std::uint8_t { Wander, Fight, Flee, Dead };
    std::uint32_t id = 0;
    std::string kind; // CreatureDef id
    std::size_t spawn = 0;
    glm::vec2 position{0.0f};
    float yaw = 0.0f;
    int health = 0;
    State state = State::Wander;
    glm::vec2 goal{0.0f}; // where it's walking to
    float wait = 0.0f;    // standing still for this long
    bool rooting = false; // nose in the mud while standing
    bool moving = false;
    bool attacking = false; // swinging at its foe this moment
    std::uint32_t foe = 0;  // who it's fighting
    float swing = 0.0f;
    float deadFor = 0.0f;
    std::uint32_t looter = 0;   // dead: who killed it, and so may loot it
    std::vector<LootItem> loot; // dead: what's still on the corpse
};

// Every creature in a world.
class CreatureWorld {
public:
    // One fighting character, for Update.
    struct Combatant {
        std::uint32_t id = 0;
        glm::vec2 position{0.0f};
        Character* character = nullptr;
        Fighter* fighter = nullptr;
        Events* own = nullptr; // what only they should hear
        bool died = false;     // set by Update: put them back at the start
    };

    void Populate(const std::vector<CreatureSpawn>& spawns, std::mt19937& random);

    const std::vector<Creature>& All() const { return m_creatures; }
    const Creature* Find(std::uint32_t id) const;
    // Whether this character can see (and fight) the creature: some only turn up later in the quest line.
    bool CanSee(const Character& who, const Creature& c) const;

    // Starts attacking a living creature (explains why not otherwise).
    bool StartAttack(Fighter& f, std::uint32_t creature, Events& own) const;
    static void StopAttack(Fighter& f);

    // Whether `who` (a Combatant id) may loot this corpse: they killed it and something's left on it.
    static bool CanLoot(std::uint32_t who, const Creature& c);
    // Takes item `index` off the corpse (-1: everything) into the bag or coin pouch, standing at `at`.
    // Returns how many were taken; explains why not otherwise. What won't fit stays on the corpse.
    int TakeLoot(std::uint32_t who, glm::vec2 at, Character& ch, std::uint32_t creature, int index, Events& events);

    // Moves the fight on. Events everyone nearby should see (blows landing, deaths) go to `world`.
    void Update(float deltaSeconds, std::vector<Combatant>& players, std::mt19937& random, Events& world);

    // A character just arrived or levelled up: makes sure their health is set.
    static void Prepare(const Character& c, Fighter& f);

private:
    Creature* FindMutable(std::uint32_t id);
    glm::vec2 RandomSpot(const CreatureSpawn& spawn, std::mt19937& random) const;
    void Wander(Creature& c, const CreatureDef& def, const CreatureSpawn& spawn, float dt, std::mt19937& random);
    // Walks toward `to` at `speed`, turning first. Returns true if it moved.
    bool Walk(Creature& c, glm::vec2 to, float speed, const CreatureSpawn& spawn, float dt);
    void Kill(Creature& c, const CreatureDef& def, Combatant& killer, std::vector<Combatant>& players, std::mt19937& random, Events& world);

    std::vector<CreatureSpawn> m_spawns;
    std::vector<Creature> m_creatures;
    std::uint32_t m_nextId = 1;
};

// Eats one of the food in a bag slot, giving back health. Raw food can't be eaten (it wants cooking), nor can
// anything at full health. Explains why not otherwise.
bool Eat(Character& c, Fighter& f, int bagSlot, Events& events);

// Counts the kill toward "kill" objectives for this kind of creature, ticking them off once there are enough.
// With `own`, says how many so far ("Killed 3/8 Goblin Raiders").
void CreditKill(Character& c, const std::string& creature, Events* own = nullptr);

} // namespace mv::game
