#pragma once

// Game content that designers write as data files rather than code: quests, and what NPCs say.
//
//   assets/data/quests/<id>.json   one quest each
//   assets/data/npcs/<id>.json     an NPC's everyday lines (what they say when no quest needs them)
//   assets/data/creatures/<id>.json  a kind of creature you can fight: its level, health, damage, loot and so on
//   assets/data/items/<id>.json    an item: what it's called, what it does, and what it's worth
//   assets/data/routines/<settlement>.json, assets/data/routes/<settlement>.json  people's daily lives (see Routines.h)
//
// Files are checked strictly when they're loaded: an unknown field, NPC, item, skill or quest is reported with the
// file and field it's in, and a set of files with any problem is not used at all. The world server refuses to start
// on a problem; a reload that finds one keeps the content it already had. See docs/QUESTS.md for the format.

#include "miravelle/shared/game/Classes.h"
#include "miravelle/shared/game/Inventory.h"
#include "miravelle/shared/game/Quest.h"
#include "miravelle/shared/game/Routines.h"

#include <algorithm>
#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace mv::game {

// A test on the character: "quest X is complete", and so on. All of a list must hold.
// (Decisions and reputation will be further kinds of condition.)
struct Condition {
    enum class Is : std::uint8_t { NotStarted, Active, Complete, Started, NotComplete };
    std::string quest;
    Is is = Is::Complete;
};

// Something that happens: on accepting or completing a quest.
struct Action {
    enum class Do : std::uint8_t { GiveItem, TakeItem, UnlockSkill };
    Do what = Do::GiveItem;
    std::string item;
    int count = 1;       // TakeItem: 0 means all of them
    std::string skill;
    std::string message; // shown to the player (may be empty)
    std::string messageMany; // TakeItem: used instead when more than one is taken; {count} is replaced
};

struct ObjectiveDef {
    std::string id;
    enum class Type : std::uint8_t {
        TurnIn,   // done when the quest is handed in
        HaveItem, // done while carrying `count` of `item`
        Kill,     // done once you've killed `count` of a `creature`
        Chat,     // done once you've said something in the chat box
        OpenReports, // done once you've opened the report window (the red ! menu button)
        WearItem, // done while `item` is equipped (worn or held)
        Examine,  // done once you've looked closely at `thing` (see Examinables())
        LoseTo,   // done once a `creature` that spares its foes (a sparring partner) has beaten you
    };
    Type type = Type::TurnIn;
    std::string text;
    std::string item;
    std::string creature;
    std::string thing; // Examine: what to look at
    int count = 1;
    bool withSkills = false; // Kill: only counts those you used your class skills on
    // Where it's done, shown on the maps while it's the objective being worked on (radius 0: nowhere in particular).
    glm::vec2 areaCenter{0.0f};
    float areaRadius = 0.0f;
};

struct ItemReward {
    std::string item;
    int count = 1;
};

// Something you can ask the giver about before taking their quest: a button on the last page of the offer.
struct QuestQuestion {
    std::string ask; // the button, e.g. "Ask about Chalzron"
    std::vector<std::string> pages; // their answer
};

// One way of finishing a quest that asks you to choose a class: whom to hand it in to, and what comes of it.
struct QuestPath {
    std::string trainer; // NPC id
    CharacterClass teaches = CharacterClass::None;
    std::vector<ItemReward> itemRewards; // their order's outfit, put straight on
    std::string completedText;           // the Quest Log's story, for those who chose it
    std::vector<std::string> pages;      // what they say; on the last page you choose
};

struct QuestDef {
    std::string id;
    std::string title;
    std::string location;
    std::string giver;  // NPC id
    std::string turnIn; // NPC id (the giver unless the file says otherwise); the first, if there are several
    std::vector<std::string> turnIns; // everyone it can be handed in to ("turnIn": ["a", "b"]): any of them will do
    bool TurnsInTo(const std::string& npc) const { return std::find(turnIns.begin(), turnIns.end(), npc) != turnIns.end(); }
    std::vector<std::string> requiresQuests; // complete before it's offered
    int requiresLevel = 1;
    CharacterClass requiresClass = CharacterClass::None; // only offered to this class (None: to anyone)
    std::string description;
    std::string completedText;
    std::vector<ObjectiveDef> objectives;
    std::vector<Action> onAccept;
    std::vector<Action> onComplete;
    std::int64_t xpReward = 0;
    std::vector<ItemReward> itemRewards;
    std::vector<QuestPath> paths; // a choice of class: each trainer is someone to hand it in to (usually empty)
    const QuestPath* PathWith(const std::string& npc) const
    {
        const auto it = std::find_if(paths.begin(), paths.end(), [&](const QuestPath& p) { return p.trainer == npc; });
        return it != paths.end() ? &*it : nullptr;
    }
    // Dialogue pages. Each is a plain line today; choices will come with Decisions.
    std::vector<std::string> offer;    // the giver, while it's on offer; hearing it out accepts the quest
    std::vector<QuestQuestion> questions; // asked on the offer's last page, before accepting
    std::vector<std::string> active;   // the giver, while it's under way
    std::vector<std::string> turnInPages; // the turn-in NPC, once every other objective is done; hearing it out completes it
    std::vector<std::string> complete; // the giver, afterwards (unless one of their everyday lines applies)
};

struct NpcLine {
    std::vector<Condition> when; // empty: always
    std::vector<std::string> pages;
};

struct NpcDialogue {
    std::string id;
    std::vector<NpcLine> lines; // the first whose conditions hold is used
};

struct LootDrop {
    std::string item;
    int count = 1;
    int countMax = 0; // above count: a random number from count to this
    int chance = 100; // percent
};

// A kind of creature: everything about it that doesn't change from one to the next.
struct CreatureDef {
    enum class Temper : std::uint8_t {
        Passive,   // runs from you
        Defensive, // fights back when attacked
        Hostile,   // attacks whoever comes near
    };
    std::string id;
    std::string name;
    std::string model; // how the client draws it ("pig")
    int level = 1;
    int health = 10;
    int damageMin = 1, damageMax = 2;
    float attackSeconds = 2.4f; // between its blows
    Temper temper = Temper::Defensive;
    float aggroRange = 6.0f;    // Hostile: how close you can come before it attacks
    float walkSpeed = 0.7f;     // pottering about (m/s)
    float runSpeed = 3.0f;      // chasing or fleeing
    std::int64_t xp = 0;        // for killing one
    float respawnSeconds = 30.0f;
    std::vector<LootDrop> loot;
    float scale = 1.0f;     // how big the client draws it, against the usual size of its model
    std::string deathWords; // what it says as it dies, heard by whoever killed it (empty: nothing)
    bool spares = false;    // beats you without killing you: leaves you on 1 health and lowers its weapon (deathWords: what it says then)
    bool oneAtATime = false; // Hostile: leaves you be while you're already fighting something, and waits its turn
};
// Models the client knows how to draw.
bool KnownCreatureModel(const std::string& model);

struct Content {
    std::vector<QuestDef> quests; // in file name order
    std::vector<NpcDialogue> npcs;
    std::vector<CreatureDef> creatures;
    // How people spend their days, and the ways between the places they go. Shared: copies of the content don't copy these.
    std::shared_ptr<const std::vector<Settlement>> settlements = std::make_shared<const std::vector<Settlement>>();
    std::shared_ptr<const std::vector<SettlementRoutes>> routes = std::make_shared<const std::vector<SettlementRoutes>>();
    std::uint64_t gameplayHash = 0; // computed on publication, independent of display text and artwork

    // Content copies share immutable definitions. Edit a local copy and replace it as a unit.
    using Catalogue = std::vector<ItemDef>;
    const Catalogue& Items() const { return *m_items; }
    std::shared_ptr<const Catalogue> ItemSnapshot() const { return m_items; }
    void ReplaceItems(Catalogue items) { m_items = std::make_shared<const Catalogue>(std::move(items)); }

    const QuestDef* FindQuest(const std::string& id) const;
    const CreatureDef* FindCreature(const std::string& id) const;
    const NpcDialogue* FindNpc(const std::string& id) const;

private:
    friend void SetContent(Content content);
    std::shared_ptr<const Catalogue> m_items = std::make_shared<const Catalogue>();
};

// Parses and checks one file's text. Problems are added to `errors` as "<file>: <field>: <what's wrong>".
bool ParseQuest(const std::string& text, const std::string& file, QuestDef& out, std::vector<std::string>& errors);
bool ParseNpc(const std::string& text, const std::string& file, NpcDialogue& out, std::vector<std::string>& errors);
bool ParseCreature(const std::string& text, const std::string& file, CreatureDef& out, std::vector<std::string>& errors);
bool ParseItem(const std::string& text, const std::string& file, ItemDef& out, std::vector<std::string>& errors);
// Checks across files: quests and NPCs that refer to each other exist, ids are unique, and so on.
void CheckContent(const Content& content, std::vector<std::string>& errors);

// Loads every file under `directory` (items/, quests/, npcs/, creatures/, routines/ and routes/). On success it becomes the content the game uses.
// On any problem nothing changes and the problems are listed in `errors`.
bool LoadContent(const std::filesystem::path& directory, std::vector<std::string>& errors);
// Uses this content directly (tests).
void SetContent(Content content);
// Combines the published gameplay rules with the collision and resource export fingerprint.
std::uint64_t CompatibilityId(std::uint64_t worldHash);
// Pin a single revision for all lookups in a background operation. Scopes nest
// on the same thread. Only the simulation thread publishes, between updates.
class ContentReadScope {
public:
    ContentReadScope();
    ~ContentReadScope();
    ContentReadScope(const ContentReadScope&) = delete;
    ContentReadScope& operator=(const ContentReadScope&) = delete;
};

// References and definition pointers are borrowed for the current update or read scope.
const Content& GetContent();
// Changes each time new content is put in use.
std::uint32_t ContentVersion();

// Notices when files under a content directory change (for reloading while developing).
class ContentWatcher {
public:
    explicit ContentWatcher(std::filesystem::path directory);
    // True when files were added, removed or changed since the last call (or construction).
    bool Changed();
    const std::filesystem::path& Directory() const { return m_directory; }

private:
    std::uint64_t Signature() const;
    std::filesystem::path m_directory;
    std::uint64_t m_signature = 0;
};

// Brings a character's quest log in line with the content: adds new quests, updates the words of known ones and
// drops ones that no longer exist, keeping each quest's progress.
void RefreshQuests(QuestLog& log);

} // namespace mv::game
