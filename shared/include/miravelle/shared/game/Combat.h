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
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace mv::game {

// Where creatures of a kind live: they're born and wander inside this rectangle, and fight inside it or close by.
struct CreatureSpawn {
    std::string creature; // id in creatures/
    glm::vec2 center;
    glm::vec2 halfSize;
    int count = 1;
    std::string requiresQuest; // only seen (and fought) by characters who have finished this quest; empty: everyone
    // Only seen while this quest is under way and its kill isn't done yet (a one-off foe, like the Goblin General).
    // Once you've killed it you still see its corpse to loot, but not the next one that comes back for someone else.
    std::string duringQuest;
    float turn = 0.0f;     // the rectangle turned about its centre (radians; its x axis then points along (cos, sin))
    glm::vec2 chase{0.0f}; // how far past its edges (along x and z) they'll go after someone

    // The nearest place to p inside the rectangle, or within reach of a chase.
    glm::vec2 Nearest(glm::vec2 p, bool chasing) const;
    glm::vec2 At(glm::vec2 local) const; // from the rectangle's own frame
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

// ---- Classes and spells ----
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
    // Spells.
    int mana = 0;
    int maxMana = 0;
    float manaRegen = 0.0f;
    float cooldowns[kSpellCount] = {}; // seconds left on each spell
    float globalCooldown = 0.0f;
    Spell queued = Spell::None;        // asked for; cast on the next update (where the world is known)
    std::uint32_t queuedTarget = 0;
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
    // A raised minion: fights for its owner (a Combatant id), never for anyone else, and crumbles in time.
    std::uint32_t owner = 0;
    float lifeLeft = 0.0f;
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
        Events own; // private events for this step, kept alongside the recipient
        bool died = false;     // set by Update: put them back at the start
    };

    void Populate(const std::vector<CreatureSpawn>& spawns, std::mt19937& random);

    const std::vector<Creature>& All() const { return m_creatures; }
    const Creature* Find(std::uint32_t id) const;
    // Whether this character can see (and fight) the creature: some only turn up later in the quest line.
    bool CanSee(const Character& who, const Creature& c) const;

    // The simulation rechecks visibility and reach while an attack is in progress.
    bool CanAttack(const Character& who, const Creature& creature) const;
    bool StartAttack(const Character& who, Fighter& f, std::uint32_t creature, Events& own) const;
    static void StopAttack(Fighter& f);
    // Asks to cast a spell (at a creature, for those that need one). Checked now as far as it can be (the class
    // knows it, it's ready, there's mana), and cast on the next Update. Explains why not otherwise.
    bool Cast(const Character& who, Fighter& f, Spell spell, std::uint32_t target, Events& own) const;

    // Whether `who` (a Combatant id) may loot this corpse: they killed it and something's left on it.
    static bool CanLoot(std::uint32_t who, const Creature& c);
    struct LootResult {
        int taken = 0;
        std::vector<LootItem> remaining;
    };
    // No index opens the corpse, -1 takes all, otherwise take one row.
    // An inaccessible corpse never returns its contents.
    LootResult Loot(std::uint32_t who, glm::vec2 at, Character& ch, std::uint32_t creature, std::optional<int> index, Events& events);

    // Moves the fight on. Events everyone nearby should see (blows landing, deaths) go to `world`.
    void Update(float deltaSeconds, std::span<Combatant> players, std::mt19937& random, Events& world);

    // A character just arrived or levelled up: makes sure their health is set.
    static void Prepare(const Character& c, Fighter& f);

private:
    Creature* FindMutable(std::uint32_t id);
    glm::vec2 RandomSpot(const CreatureSpawn& spawn, std::mt19937& random) const;
    void Wander(Creature& c, const CreatureDef& def, const CreatureSpawn& spawn, float dt, std::mt19937& random);
    // Walks toward `to` at `speed`, turning first. Returns true if it moved.
    bool Walk(Creature& c, glm::vec2 to, float speed, const CreatureSpawn& spawn, float dt);
    void Kill(Creature& c, const CreatureDef& def, Combatant& killer, std::span<Combatant> players, std::mt19937& random, Events& world);
    // Damage from a character (or their minion): the creature dies, or turns on them.
    // `source`: what struck it, when it wasn't the character themselves (a minion's kind), for the sound of it.
    void Hurt(Creature& c, const CreatureDef& def, int damage, Combatant& by, std::span<Combatant> players, std::mt19937& random, Events& world,
        const std::string& source = {});
    void CastQueued(Combatant& p, std::span<Combatant> players, std::mt19937& random, Events& world);
    void UpdateMinion(Creature& m, float dt, std::span<Combatant> players, std::mt19937& random, Events& world);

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
