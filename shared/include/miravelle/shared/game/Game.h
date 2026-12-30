#pragma once

// The game's rules: what a character owns and knows, and what happens when they talk to someone or chop a tree.
//
// The world server runs these for every player, so nobody can give themselves items or experience. The client
// runs the very same code only when it's playing offline. Either way, each change is reported as a list of
// events ("you received logs", "quest complete") that the client turns into messages and banners.

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/Skills.h"
#include "miravelle/shared/progression/Experience.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace mv::game {

// Everything about a character that the server keeps (and, later, saves).
struct Character {
    Experience experience;
    Inventory bag;
    Equipment gear; // worn and held, not in the bag
    Toolbelt belt;  // tools carried on the belt (once Ysolde has shown you how), not in the bag
    Bank bank;      // kept at the Bank of Brightwater (once you have an account there)
    SkillBook skills;
    QuestLog quests;
    std::int64_t coins = 0; // the coin pouch: every coin goes here, never in the bag
};

// A new character: level 1, empty bag, and the tutorial's quests not yet started.
Character NewCharacter();

// ---- Events ----

enum class EventType : std::uint8_t {
    Message = 1,     // text (warning: shown in red)
    QuestStarted,    // id
    QuestCompleted,  // id
    Experience,      // amount, text = what it was for, count = levels gained
    ItemReceived,    // id, count, text = message to show (may be empty)
    SkillUnlocked,   // id
    SkillExperience, // id, amount, count = levels gained
    ChopStopped,     // tree: you're no longer chopping it
    TreeFelled,      // tree, position = where the woodcutter stood (it falls away from them)
    TreeRegrown,     // tree
    Equipped,        // id, count = the EquipSlot it went into
    Unequipped,      // id, count = the EquipSlot it came out of
    CreatureHit,     // entity, amount = damage, position = where it is
    CreatureDied,    // entity, text = its name, position
    PlayerHurt,      // amount = damage, text = what did it, entity = the creature
    PlayerDied,      // text = what did it, entity = the creature
    AttackStopped,   // entity: you're no longer attacking it (you walked away)
    QuestAbandoned,  // id
    SmeltStopped,    // you're no longer smelting
    QuestProgress,   // text: "Killed 3/8 Goblin Raiders" (shown big on screen as well as in the messages)
    FishStopped,     // you're no longer fishing
    Ate,             // id: the food you ate
    CookStopped,     // you're no longer cooking
    CreatureSays,    // text: what it says, entity: the creature (its last words, say), over its head and in the messages
    BankOpened,      // a teller has opened your account for you: show the bank
    BankChanged,     // something went into or out of the bank
    SpellCast,       // count = the Spell, position = where the caster stood, entity = the creature it struck (or the minion raised)
};

struct Event {
    EventType type = EventType::Message;
    std::string id;
    std::string text;
    std::int64_t amount = 0;
    std::int32_t count = 0;
    std::uint32_t tree = 0;
    glm::vec2 position{0.0f};
    bool warning = false;
    std::uint32_t entity = 0; // a creature
};
using Events = std::vector<Event>;

// ---- Rewards ----

// Each returns what actually happened, and adds events describing it.
int GiveItem(Character& c, const std::string& item, int count, const std::string& message, Events& events);
void GainExperience(Character& c, std::int64_t amount, const std::string& reason, Events& events);
void UnlockSkill(Character& c, const std::string& skill, Events& events);
void GainSkillXp(Character& c, const std::string& skill, std::int64_t amount, Events& events);

// Container transfers are shared by the offline client and authoritative world.
// Rejections may report a warning but never change the containers.
enum class TransferStatus { Applied, Locked, InvalidSlot, Empty, InvalidItem, BagFull, BankFull, StackLimit, NoChange };

struct TransferResult {
    TransferStatus status;
    int moved = 0; // units transferred, or slots emptied for Deposit All
    explicit operator bool() const { return status == TransferStatus::Applied; }
};

// Puts on (or takes in hand) the item in this bag slot. Whatever was in its place goes back into the bag.
TransferResult Equip(Character& c, int bagSlot, Events& events);
// Takes off this slot's item and puts it in the bag (if there's room).
TransferResult Unequip(Character& c, EquipSlot slot, Events& events);
// ---- Items on the ground ----

// Something a player dropped. Only they see it, and it lasts kLifetime seconds before it's gone for good.
struct GroundItem {
    std::uint32_t id = 0;
    std::string item;
    int count = 1;
    glm::vec3 position{0.0f};
    float age = 0.0f;
};
struct GroundItems {
    std::vector<GroundItem> items;
    std::uint32_t nextId = 1;
    static constexpr float kLifetime = 300.0f;
    static constexpr std::size_t kMax = 40; // the oldest goes when there are more
    const GroundItem* Find(std::uint32_t id) const;
    // Ages them; true if any vanished.
    bool Update(float deltaSeconds);
};
inline constexpr float kPickUpReach = 1.6f;

// Puts everything in this bag slot (the whole stack) on the ground at `at`. False if the slot is empty.
bool DropItem(Character& c, int bagSlot, glm::vec3 at, GroundItems& ground, Events& events);
// Picks a dropped item back up, if the character is close enough and has room. True if the ground changed.
bool PickUp(Character& c, GroundItems& ground, std::uint32_t id, glm::vec2 position, Events& events);
// An axe in hand (shown on the character).
bool HoldingAxe(const Character& c);
// An axe in hand or in the bag: enough to chop trees with.
bool HasAxe(const Character& c);
// What others see of a character's gear, in a byte: bit 0 helmet, 1 platebody, 2 platelegs (anything in those slots);
// bits 3-4 what's in hand (GearHand).
enum class GearHand : std::uint8_t { Empty = 0, Axe = 1, Pickaxe = 2, Sword = 3 };
std::uint8_t PackGear(const Character& c);
// Bit 5 a cloak; bit 6 the Gravewarden's robes (with bit 0, its hood rather than a helmet); bit 7 a bone staff in hand.
struct ShownGear {
    bool helmet = false, platebody = false, platelegs = false;
    GearHand hand = GearHand::Empty;
    bool cloak = false;
    bool robes = false, hood = false, boneStaff = false;
};
ShownGear UnpackGear(std::uint8_t bits);
// The same for a pickaxe, to mine rocks with.
bool HoldingPickaxe(const Character& c);
bool HasPickaxe(const Character& c);

// Ticks quest objectives that depend on what you carry. Called after every change.
void UpdateObjectives(Character& c);
// What the quest tracker shows for a quest: its current objective, with a count where there's one ("... (2/4)").
std::string TrackedObjective(const Character& c, const std::string& quest);

// ---- NPCs and quests (the tutorial on Velthymyr) ----

struct NpcDef {
    std::string id;
    std::string name;
    glm::vec2 position; // XZ
    float restingYaw;   // radians, 0 faces +Z
    int level = 1;      // shown in their frame when selected
    float scale = 1.0f; // how big they're drawn (and how far round their body reaches)
    std::string appearsWith; // a quest: they're only there once it's been taken (empty: always there)
    std::string goneWith;    // a quest: they're gone once it's been taken (the Goblin General, who you then fight)
    std::string diesWith;    // a quest: once it's been taken, only their body is left where they stood
    std::string awayDuring;  // a quest: they step away while it's under way and not yet ready to hand in (Sir Aldwin,
                             // who meets you in the sparring ring instead)
    // How someone without a look of their own is drawn (the villagers of Brightwater): words the client reads,
    // such as "female apron", "guard beard", "child", or what they're busy with ("cook", "smith", "chop").
    std::string look;
};
const std::vector<NpcDef>& TutorialNpcs();
const NpcDef* FindNpc(const std::string& id);
// Whether this character can see (and talk to) them now.
bool NpcPresent(const Character& c, const std::string& id);
// Whether only their body is left, for this character (see NpcDef::diesWith).
bool NpcDead(const Character& c, const std::string& id);

// The Hero Returns: from the moment King Joshua sends you back to the castle, Velthymyr has been burned, and
// everyone you knew on it is dead. Whoever has seen that only sees others who have, anywhere on the island.
inline constexpr const char* kBurnedQuest = "the_hero_returns";
bool WorldBurned(const Character& c);

// The King Across the Sea: once Joshua has sent you over, you're on the mainland (Miravelle) for good.
inline constexpr const char* kMainlandQuest = "the_king_across_the_sea";
// Finishing it makes you a Necromancer (see game::ClassOf): Morrigan teaches you, and dresses you in the robes.
inline constexpr const char* kNecromancyQuest = "choosing_a_path";
bool OnMainland(const Character& c);

// The Keeper of the Stones: Ysolde shows you how to bind your tools to a toolbelt, so they take no room in the bag.
// From then on every tool you carry goes on it; a better one of a kind takes the old one's place, which goes back
// in the bag.
inline constexpr const char* kToolbeltQuest = "the_keeper_of_the_stones";
bool HasToolbelt(const Character& c);
// Moves the tools in the bag onto the toolbelt (where the belt is empty for that kind, or they're better). Does
// nothing without a toolbelt. Returns true if anything moved.
TransferResult BeltTools(Character& c, Events& events);
// Takes a tool off the belt and puts it in the bag (to hold it, say). False if there's none, or the bag is full.
TransferResult TakeFromBelt(Character& c, ToolKind kind, Events& events);
// A Word with the Tellers: Ysolde sends you to the Bank of Brightwater, and any teller there opens an account for
// you. From then on talking to a teller opens the bank.
inline constexpr const char* kBankQuest = "a_word_with_the_tellers";
bool HasBank(const Character& c);
// One of the bank's tellers (anyone at the counter can open the bank for you).
bool IsTeller(const std::string& npc);
// Standing close enough to a teller to use the bank (the server checks this before every bank action).
bool NearTeller(glm::vec2 position);
// Puts `count` of what's in a bag slot into the bank (count <= 0, or more than there is: all of it; for things that
// don't stack in the bag, that many of the same item from across the bag). A new kind of item goes in `tab`.
TransferResult BankDeposit(Character& c, int bagSlot, int count, int tab, Events& events);
// All slots move together or none do. On success moved counts emptied slots.
TransferResult BankDepositAll(Character& c, int tab, Events& events);
// Takes up to `count` from a bank slot into the bag (count <= 0: as many as fit).
TransferResult BankWithdraw(Character& c, int index, int count, Events& events);
// Moves a bank slot onto another (swapping them), within a tab or into another one.
TransferResult BankMove(Character& c, int from, int to, Events& events);
// Whether the character has a fishing rod (in the bag or on the belt).
bool HasFishingRod(const Character& c);
// If the character is standing in the wrong land (on the island once they belong on the mainland, or the other way
// round), where to put them instead: the stone circle on the mainland, or the island's spawn (`islandSpawn`).
std::optional<glm::vec2> WrongLand(const Character& c, glm::vec2 position, glm::vec2 islandSpawn);

// Phasing: places that look different depending on how far along the story you are (the goblin camp is empty until
// you're ready to fight; the Goblin General is only on the road once Kyron has sent you to him). Everyone shares
// one world, but two players at different points in the story don't see each other while either is in such a place,
// so nobody is seen fighting thin air.
struct PhasedArea {
    glm::vec2 center; // XZ
    float radius;
    std::string quest;
    bool needsComplete; // true: in phase once the quest is complete; false: once it's been taken
    bool byStage = false; // instead: not taken, under way and done are three different phases
};
const std::vector<PhasedArea>& PhasedAreas();
// Which phase of this place the character is in.
int PhaseOf(const Character& c, const PhasedArea& area);
// Compute once per character per tick, then compare across all nearby players.
class PhaseView {
public:
    PhaseView(const Character& character, glm::vec2 position);
    bool Matches(const PhaseView& other) const;

private:
    struct Area { int phase; bool inside; };
    std::vector<Area> m_areas; // in PhasedAreas() order
};

// Whether these two players, standing where they are, can see each other.
bool SamePhase(const Character& a, glm::vec2 aPosition, const Character& b, glm::vec2 bPosition);
inline constexpr float kTalkDistance = 2.4f;  // close enough to start talking
inline constexpr float kTalkLeaveDistance = 5.0f; // walking further than this ends the conversation

// What an NPC says to this character now.
std::vector<std::string> DialogueFor(const Character& c, const std::string& npc);
// What you can ask them before taking the quest they're offering (empty unless they're offering one).
std::vector<QuestQuestion> QuestionsFor(const Character& c, const std::string& npc);
// "!" (has a quest for you), "?" (waiting on you) or empty.
std::string QuestMarkerFor(const Character& c, const std::string& npc);
// The character has heard an NPC out: starts or finishes quests, hands over items.
void FinishConversation(Character& c, const std::string& npc, Events& events);
// Gives up a quest under way: it goes back to not started (to be taken up again from whoever gave it),
// and whatever it handed over on accepting is taken back, so taking it again doesn't hand out a second.
// False if the quest isn't under way.
bool AbandonQuest(Character& c, const std::string& quest, Events& events);

// ---- Trees ----

// Trees and rocks share one list: both are worked with a swing of a tool, give something, and come back
// after a while. A rock is mined with a pickaxe (Mining) for stone; a tree is chopped with an axe (Lumbering).
struct TreeInfo {
    glm::vec3 base{0.0f};
    float trunkRadius = 0.3f; // for a rock, its radius
    bool rock = false;
};
// Tree positions as bytes, exported by the client next to the collision shapes so the server knows where they are.
std::vector<std::uint8_t> SaveTrees(const std::vector<TreeInfo>& trees);
bool LoadTrees(std::span<const std::uint8_t> data, std::vector<TreeInfo>& trees);

inline constexpr float kChopReach = 1.3f;      // beyond the trunk: close enough to start chopping
inline constexpr float kChopLeaveReach = 2.0f; // beyond the trunk: walking further stops you
inline constexpr float kChopSeconds = 1.2f;    // one swing of the axe
inline constexpr float kBlowFraction = 0.7f;   // the blow lands this far through a swing
inline constexpr int kMaxBlows = 6;            // no tree takes more
inline constexpr std::int64_t kXpPerLog = 25;
inline constexpr std::int64_t kXpPerStone = 20;

// Which trees are standing, shared by everyone in the world.
class TreeField {
public:
    TreeField() = default;
    explicit TreeField(std::vector<TreeInfo> trees);

    std::size_t Count() const { return m_trees.size(); }
    std::vector<std::uint8_t> Serialize() const { return SaveTrees(m_trees); }
    std::uint64_t WorldHash(std::uint64_t shapesHash) const;
    const TreeInfo& Info(std::uint32_t tree) const { return m_trees[tree]; }
    bool Standing(std::uint32_t tree) const { return tree < m_trees.size() && m_downFor[tree] < 0.0f; }
    // Cuts it down; it grows back after kRegrowSeconds.
    void Fell(std::uint32_t tree);
    void SetStanding(std::uint32_t tree);
    // Grows back trees whose time has come, adding TreeRegrown events.
    void Update(float deltaSeconds, Events& events);
    std::vector<std::uint32_t> Felled() const;

    // Every tree on Velthymyr is a regular tree. Other kinds (with their own times) come with the mainland.
    static constexpr float kRegrowSeconds = 18.0f;

private:
    std::vector<TreeInfo> m_trees;
    std::vector<float> m_downFor; // seconds since felled; negative while standing
};

// A character working at a tree.
struct Chopping {
    int tree = -1; // -1: not chopping
    float time = 0.0f;
    int blows = 0;
};

// Starts chopping (or mining, for a rock), if the character has the tool and is standing at it. Otherwise explains why not.
bool StartChopping(const Character& c, Chopping& chop, const TreeField& trees, std::uint32_t tree, glm::vec2 position, Events& events);
// Swings away. Each blow may fell the tree (more likely at higher Lumbering levels), which gives logs and XP.
// Events for the woodcutter go to `own`; things everyone nearby should see (the tree falling) go to `world`.
void UpdateChopping(Character& c, Chopping& chop, TreeField& trees, glm::vec2 position, float deltaSeconds, std::mt19937& random,
    Events& own, Events& world);

// ---- Smelting ----

// The castle's smelter, in the courtyard's south-east corner. Stone goes in, Stone Bars come out.
inline constexpr glm::vec2 kSmelterPosition{24.5f, -24.5f};
inline constexpr float kSmelterRadius = 1.3f;
inline constexpr float kSmeltReach = 1.5f;     // beyond the smelter's edge: close enough to use it
inline constexpr float kSmeltSeconds = 2.4f;   // one stone into one bar

struct Smelting {
    bool active = false;
    float time = 0.0f;
};
// Starts feeding the smelter, if the character has stone and is standing at it. Otherwise explains why not.
bool StartSmelting(const Character& c, Smelting& smelt, glm::vec2 position, Events& events);
// Each kSmeltSeconds turns one Stone into a Stone Bar, until the stone runs out or they walk off.
void UpdateSmelting(Character& c, Smelting& smelt, glm::vec2 position, float deltaSeconds, Events& events);

// ---- Fishing ----

// Cast from the lake's bank or the end of the jetty, with a fishing rod in the bag. Each kFishSeconds there's a
// chance of a bite (better at higher Fishing levels), and each fish caught is a Raw Trout and some Fishing XP.
inline constexpr float kFishSeconds = 3.0f;
inline constexpr std::int64_t kXpPerFish = 30;

struct Fishing {
    bool active = false;
    float time = 0.0f;
};
// Whether someone standing here is at the water's edge on the open bank (not on or by the jetty).
bool AtFishingWater(glm::vec2 position);
// Where to stand on the bank to fish toward `from` (a point on the water, or where they are), clear of the jetty.
glm::vec2 FishingSpotNear(glm::vec2 from);
// Starts fishing, if the character knows how, has a rod and is at the water. Otherwise explains why not.
bool StartFishing(const Character& c, Fishing& fish, glm::vec2 position, Events& events);
// Waits for bites; stops when they walk away or the bag is full.
void UpdateFishing(Character& c, Fishing& fish, glm::vec2 position, float deltaSeconds, std::mt19937& random, Events& events);

// ---- Cooking ----

// Over the fire by the fisherman's hut: each kCookSeconds (quicker at higher Cooking levels) turns one raw fish
// in the bag into a cooked one, until there are none left or they walk away.
inline constexpr float kCookReach = 2.6f;   // from the middle of the fire
inline constexpr float kCookSeconds = 2.6f;
inline constexpr std::int64_t kXpPerCook = 30;

struct Cooking {
    bool active = false;
    float time = 0.0f;
};
// Where to stand to cook, across the fire from Rona.
glm::vec2 CookingSpot();
// Whether there's anything in the bag that can be cooked.
bool HasCookable(const Character& c);
bool StartCooking(const Character& c, Cooking& cook, glm::vec2 position, Events& events);
void UpdateCooking(Character& c, Cooking& cook, glm::vec2 position, float deltaSeconds, Events& events);

// ---- Things to examine ----

// Something in the world you can look at closely (click it, and walk up to it): the hero's statue at the guild.
struct Examinable {
    std::string id;
    std::string name;     // shown when you point at it: "Examine <name>"
    glm::vec2 position;   // XZ, its middle
    float radius;         // how far its body reaches out (for pointing at it)
    float height;         // how tall it stands, from the ground
    glm::vec2 standAt;    // where to walk to, to look at it
    std::string text;     // what you see
    std::string bodyOf;   // an NPC: it's their body, only there once they've died (empty: always there)
};
const std::vector<Examinable>& Examinables();
const Examinable* FindExaminable(const std::string& id);
// Whether it's there to be examined, for this character.
bool CanExamine(const Character& c, const Examinable& e);
inline constexpr float kExamineReach = 4.5f; // from its middle
// Looks at it, if close enough: says what you see, and ticks off any quest objective to examine it.
// Returns true if a quest objective was done by it.
bool Examine(Character& c, const std::string& id, glm::vec2 position, Events& events);

// ---- Developer shortcuts (offline, or on a --dev server) ----

struct DevSetup {
    std::int64_t xp = 0;
    std::vector<std::pair<std::string, int>> items;
    std::vector<std::pair<std::string, QuestStage>> quests;
    bool Empty() const { return xp <= 0 && items.empty() && quests.empty(); }
};
void ApplyDevSetup(Character& c, const DevSetup& setup);

} // namespace mv::game
