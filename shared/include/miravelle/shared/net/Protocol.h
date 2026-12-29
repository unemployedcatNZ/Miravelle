#pragma once

// Every message the client and the world server send each other.
//
// Raise kProtocolVersion whenever a message changes shape: a client and server with different
// versions refuse to talk (the client is told to update) instead of misreading each other.

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Combat.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/game/Reports.h"
#include "miravelle/shared/net/ByteStream.h"
#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/Weather.h"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mv::net {

inline constexpr std::uint32_t kProtocolVersion = 35;
inline constexpr std::uint16_t kDefaultPort = 27500;      // world server
inline constexpr std::uint16_t kDefaultLoginPort = 27400; // login server
inline constexpr int kTickRate = 20; // server simulation and update rate (per second)

inline constexpr std::size_t kMaxNameLength = 20;
inline constexpr std::size_t kMaxCommandsPerInput = 48;
inline constexpr std::size_t kMaxEntitiesPerSnapshot = 48;

// ENet channels. Reliable messages arrive once, in order; unreliable ones may be lost, and late ones are dropped.
enum class Channel : std::uint8_t { Reliable = 0, Unreliable = 1 };
inline constexpr std::size_t kChannelCount = 2;

enum class MessageType : std::uint8_t {
    Hello = 1,   // client -> server, first message after connecting
    Welcome,     // server -> client, you're in
    Reject,      // server -> client, you're not (then disconnects)
    Input,       // client -> server, movement commands
    PlayerState, // server -> client, where the server has you after your commands
    Snapshot,    // server -> client, other characters near you
    EntityEnter, // server -> client, someone came into view
    EntityLeave, // server -> client, someone went out of view (or logged off)
    Goodbye,     // either way: leaving on purpose (logging out, or being removed)
    FinishTalk,  // client -> server, heard an NPC out
    StartChop,   // client -> server, start chopping a tree
    StopChop,    // client -> server, stop chopping
    DevSetup,    // client -> server, developer shortcuts (only --dev servers accept them)
    Progress,    // server -> client, everything about your character (bag, skills, quests, XP)
    GameEvents,  // server -> client, what just happened (messages, rewards, trees falling)
    TreeStates,  // server -> client, which trees are down (on joining)

    // With the login server.
    AccountRequest,   // client -> login, log in or make an account
    CharacterList,    // login -> client, your characters (or why not)
    CreateCharacter,  // client -> login
    DeleteCharacter,  // client -> login
    PlayRequest,      // client -> login, enter the world as this character
    PlayTicket,       // login -> client, a one-time ticket and where the world server is

    EquipItem,   // client -> server, put on the item in this bag slot
    UnequipItem, // client -> server, take off what's in this equipment slot
    UseGate,     // client -> server, open or close a gate
    GateStates,  // server -> client, which gates are open (on joining, and whenever one moves)
    Attack,      // client -> server, start attacking this creature
    StopAttack,  // client -> server, stop attacking
    Creatures,   // server -> client, the creatures near you, and your own health and target
    ChatSay,     // client -> server, something typed into the chat box
    ChatLine,    // server -> client, a line for the chat box (someone speaking, or the server telling you something)
    AbandonQuest, // client -> server, give up a quest under way (from the Quest Log)
    OpenedReports, // client -> server, the report window was opened (for the quest that introduces it)
    SubmitReport,  // client -> server, a report about another player
    RequestReports, // client -> server, staff only: send me the reports
    ReportList,    // server -> client, staff only: the newest reports
    UpdateReport,  // client -> server, staff only: change a report's status and note
    ListCharacters, // client -> login, your characters again (after logging out of the world)
    DropItem,       // client -> server, put what's in this bag slot on the ground
    PickUpItem,     // client -> server, pick a dropped item back up
    GroundState,    // server -> client, the items you've dropped that are still lying about
    StartSmelt,     // client -> server, start feeding stone into the castle smelter
    StopSmelt,      // client -> server, stop
    EatItem,        // client -> server, eat the food in this bag slot
    OpenLoot,       // client -> server, what's on this corpse?
    LootContents,   // server -> client, what's on a corpse you're looting (empty: nothing left)
    TakeLoot,       // client -> server, take one thing off a corpse, or everything
    StartFish,      // client -> server, cast a line into the lake
    StopFish,       // client -> server, reel in
    StartCook,      // client -> server, start cooking over the fisherman's fire
    StopCook,       // client -> server, stop
    ExamineThing,   // client -> server, look closely at something (see game::Examinables)
    TakeTool,       // client -> server, take this tool off the toolbelt and put it in the bag
    BankDeposit,    // client -> server, put (some of) a bag slot in the bank (standing at a teller)
    BankDepositAll, // client -> server, put everything in the bag in the bank
    BankWithdraw,   // client -> server, take (some of) a bank slot out into the bag
    BankMove,       // client -> server, move a bank slot onto another (swapping them), maybe in another tab
    MarketPrices,   // server -> client, what items are worth now (on joining, and whenever a price moves)
    CastSpell,      // client -> server, cast a spell from the action bar (at a creature, for those that need one)

    Weather,        // server -> client, on entry and forecast changes
    Last = Weather, // keep this the last one above: anything past it is thrown away as unknown
};

enum class RejectReason : std::uint8_t { VersionMismatch = 1, ServerFull, BadRequest, LoginRequired, ContentMismatch };

// What a character is doing, for others to see.
enum class Action : std::uint8_t { None = 0, Chopping = 1, Fighting = 2, Mining = 3, Fishing = 4, Cooking = 5 };

// Bit flags in Hello::appearance and EntityEnter::appearance.
inline constexpr std::uint8_t kAppearanceFemale = 1;

struct Hello {
    std::uint32_t protocolVersion = kProtocolVersion;
    std::string gameVersion;
    std::string name;
    std::uint64_t resumeToken = 0; // from an earlier Welcome, to pick up the same character after a dropped connection
    std::optional<glm::vec2> spawn; // developer servers only: where to start
    std::uint8_t appearance = 0;
    std::string ticket; // from the login server; empty for a guest (developer servers only)
    std::uint64_t compatibility = 0; // world exports and gameplay definitions
};

struct Welcome {
    std::uint32_t playerId = 0;
    std::uint64_t resumeToken = 0;
    std::uint16_t tickRate = kTickRate;
    std::uint64_t worldHash = 0; // CollisionWorld::ShapesHash() of the server's world
    bool resumed = false;        // true: the character was kept from an earlier connection
    std::uint32_t lastSequence = 0; // number your movement commands on from here
    std::string name;
    CharacterState state;
    float yaw = 0.0f;
    game::Role role = game::Role::Player;
};

struct Reject {
    RejectReason reason = RejectReason::BadRequest;
    std::string message; // shown to the player
};

// One frame of movement, exactly as the client simulated it. The server runs the same commands, in the same order,
// through the same code, so both end up in the same place unless something (lag, cheating) gets in the way.
struct MoveCommand {
    std::uint32_t sequence = 0;
    float deltaSeconds = 0.0f;
    glm::vec2 direction{0.0f}; // world XZ, length 0..1
    float speed = 0.0f;
    bool jump = false;
    float yaw = 0.0f; // which way the character faces (cosmetic)
    Action action = Action::None;
};

struct Input {
    std::vector<MoveCommand> commands; // oldest first; the newest few are repeated each time in case packets are lost
};

struct PlayerState {
    std::uint32_t serverTick = 0;
    std::uint32_t lastSequence = 0; // the newest of your commands the server has run (0: none yet)
    CharacterState state;
    bool respawned = false; // the server moved you (fell in the sea): don't smooth the jump
};

struct EntityState {
    std::uint32_t id = 0;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float speed = 0.0f; // horizontal, m/s, for the walk animation
    bool grounded = true;
    Action action = Action::None;
    std::uint8_t gear = 0; // what they're wearing and holding, for others to see (game::PackGear)
};

struct Snapshot {
    std::uint32_t serverTick = 0;
    std::vector<EntityState> entities;
};

struct EntityEnter {
    std::string name;
    std::uint8_t appearance = 0;
    game::Role role = game::Role::Player;
    EntityState state;
};

struct EntityLeave {
    std::uint32_t id = 0;
};

struct Goodbye {
    std::string reason;
};

std::vector<std::uint8_t> Encode(const Hello& m);
std::vector<std::uint8_t> Encode(const Welcome& m);
std::vector<std::uint8_t> Encode(const Reject& m);
std::vector<std::uint8_t> Encode(const Input& m);
std::vector<std::uint8_t> Encode(const PlayerState& m);
std::vector<std::uint8_t> Encode(const Snapshot& m);
std::vector<std::uint8_t> Encode(const EntityEnter& m);

struct AccountRequest {
    std::uint32_t protocolVersion = kProtocolVersion;
    bool createAccount = false; // false: log in
    std::string email;
    std::string password;
};
struct CharacterInfo {
    std::int64_t id = 0;
    std::string name;
    std::uint8_t appearance = 0;
    std::uint16_t level = 1;
    std::uint8_t gear = 0; // what they're wearing and holding (game::PackGear)
};
struct CharacterList {
    bool ok = false; // result of the account or character action, independent of the following read
    std::string message; // why not, or news ("Character deleted.")
    std::vector<CharacterInfo> characters;
    bool refreshFailed = false; // authenticated, retry ListCharacters without repeating the action
};
struct CreateCharacterRequest {
    std::string name;
    std::uint8_t appearance = 0;
};
struct DeleteCharacterRequest {
    std::int64_t id = 0;
};
struct PlayRequest {
    std::int64_t id = 0;
};
struct ListCharactersRequest {};
struct PlayTicket {
    std::string ticket;
    std::string host;
    std::uint16_t port = kDefaultPort;
};

std::vector<std::uint8_t> Encode(const AccountRequest& m);
std::vector<std::uint8_t> Encode(const CharacterList& m);
std::vector<std::uint8_t> Encode(const CreateCharacterRequest& m);
std::vector<std::uint8_t> Encode(const DeleteCharacterRequest& m);
std::vector<std::uint8_t> Encode(const PlayRequest& m);
std::vector<std::uint8_t> Encode(const PlayTicket& m);
bool Decode(std::span<const std::uint8_t> data, AccountRequest& m);
bool Decode(std::span<const std::uint8_t> data, CharacterList& m);
bool Decode(std::span<const std::uint8_t> data, CreateCharacterRequest& m);
bool Decode(std::span<const std::uint8_t> data, DeleteCharacterRequest& m);
bool Decode(std::span<const std::uint8_t> data, PlayRequest& m);
bool Decode(std::span<const std::uint8_t> data, PlayTicket& m);
std::vector<std::uint8_t> Encode(const ListCharactersRequest& m);
bool Decode(std::span<const std::uint8_t> data, ListCharactersRequest& m);

struct EquipItem {
    std::uint8_t bagSlot = 0;
};
struct UnequipItem {
    EquipSlot slot = EquipSlot::MainHand;
};
struct DropItem {
    std::uint8_t bagSlot = 0;
};
struct TakeTool {
    ToolKind kind = ToolKind::Axe;
};
std::vector<std::uint8_t> Encode(const TakeTool& m);
bool Decode(std::span<const std::uint8_t> data, TakeTool& m);
// count <= 0: all of it. tab: where a new kind of item goes.
struct BankDeposit {
    std::uint8_t bagSlot = 0;
    std::int32_t count = 0;
    std::uint8_t tab = 0;
};
std::vector<std::uint8_t> Encode(const BankDeposit& m);
bool Decode(std::span<const std::uint8_t> data, BankDeposit& m);
struct BankDepositAll {
    std::uint8_t tab = 0;
};
std::vector<std::uint8_t> Encode(const BankDepositAll& m);
bool Decode(std::span<const std::uint8_t> data, BankDepositAll& m);
struct BankWithdraw {
    std::uint16_t slot = 0; // across the whole bank (see Bank)
    std::int32_t count = 0; // <= 0: as many as fit
};
std::vector<std::uint8_t> Encode(const BankWithdraw& m);
bool Decode(std::span<const std::uint8_t> data, BankWithdraw& m);
struct BankMove {
    std::uint16_t from = 0, to = 0;
};
std::vector<std::uint8_t> Encode(const BankMove& m);
bool Decode(std::span<const std::uint8_t> data, BankMove& m);
struct PickUpItem {
    std::uint32_t id = 0;
};
struct GroundState {
    std::vector<game::GroundItem> items;
};
std::vector<std::uint8_t> Encode(const DropItem& m);
bool Decode(std::span<const std::uint8_t> data, DropItem& m);
std::vector<std::uint8_t> Encode(const PickUpItem& m);
bool Decode(std::span<const std::uint8_t> data, PickUpItem& m);
std::vector<std::uint8_t> Encode(const GroundState& m);
bool Decode(std::span<const std::uint8_t> data, GroundState& m);
std::vector<std::uint8_t> Encode(const EquipItem& m);
std::vector<std::uint8_t> Encode(const UnequipItem& m);
bool Decode(std::span<const std::uint8_t> data, EquipItem& m);
bool Decode(std::span<const std::uint8_t> data, UnequipItem& m);

struct UseGate {
    std::uint8_t gate = 0;
    bool open = true;
};
struct GateStates {
    std::vector<std::uint32_t> open;
};
std::vector<std::uint8_t> Encode(const UseGate& m);
std::vector<std::uint8_t> Encode(const GateStates& m);
bool Decode(std::span<const std::uint8_t> data, UseGate& m);
bool Decode(std::span<const std::uint8_t> data, GateStates& m);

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
inline constexpr std::uint8_t kCreatureMoving = 1, kCreatureRooting = 2, kCreatureAttacking = 4, kCreatureDead = 8, kCreatureFighting = 16,
                                 kCreatureLootable = 32, // a corpse you may loot
                                 kCreatureMinion = 64,   // someone's raised minion: not to be fought
                                 kCreatureYours = 128;   // ...and it's yours
struct CreatureState {
    std::uint32_t id = 0;
    std::string kind;
    glm::vec2 position{0.0f};
    float yaw = 0.0f;
    std::int32_t health = 0;
    std::uint8_t flags = 0;
};
struct Creatures {
    std::int32_t health = 0, maxHealth = 0; // yours
    std::uint32_t target = 0;              // what you're attacking (0: nothing)
    bool swinging = false;                 // you're in reach and swinging
    std::int32_t mana = 0, maxMana = 0;    // yours (none without a class)
    float globalCooldown = 0.0f;
    std::vector<float> cooldowns;          // seconds left on each spell, by game::Spell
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

// Chat. Lines are at most this many characters (UTF-8 code points); the server checks, trims and logs them.
inline constexpr std::size_t kMaxChatLength = 200;
enum class ChatChannel : std::uint8_t { Say = 0, System = 1 };
struct Weather {
    double serverTime = 0;
    weather::Forecast forecast;
};
std::vector<std::uint8_t> Encode(const Weather& m);
bool Decode(std::span<const std::uint8_t> data, Weather& m);

struct ChatSay {
    std::string text;
};
struct ChatLine {
    ChatChannel channel = ChatChannel::Say;
    std::string from; // who said it (empty for System)
    std::string text;
};
std::vector<std::uint8_t> Encode(const ChatSay& m);
std::vector<std::uint8_t> Encode(const ChatLine& m);
bool Decode(std::span<const std::uint8_t> data, ChatSay& m);
bool Decode(std::span<const std::uint8_t> data, ChatLine& m);

struct AbandonQuest {
    std::string quest;
};
std::vector<std::uint8_t> Encode(const AbandonQuest& m);
bool Decode(std::span<const std::uint8_t> data, AbandonQuest& m);

// Reporting players. Descriptions and notes are at most game::kMaxReportLength characters.
struct OpenedReports {};
struct SubmitReport {
    std::string reported; // the character's name
    game::ReportCategory category = game::ReportCategory::Other;
    std::string description;
};
struct RequestReports {};
struct ReportEntry {
    std::int64_t id = 0;
    std::string reporter, reported;
    game::ReportCategory category = game::ReportCategory::Other;
    game::ReportStatus status = game::ReportStatus::Open;
    std::string description;
    std::string note;      // the staff's
    std::string handledBy; // who last changed it (empty: nobody yet)
    std::string created;   // "2026-12-17 14:05" (server time)
    std::string updated;   // the same, or empty
};
inline constexpr std::size_t kMaxReportsListed = 100;
struct ReportList {
    std::vector<ReportEntry> reports; // newest first
};
struct UpdateReport {
    std::int64_t id = 0;
    game::ReportStatus status = game::ReportStatus::Open;
    std::string note;
};
std::vector<std::uint8_t> Encode(const OpenedReports& m);
std::vector<std::uint8_t> Encode(const SubmitReport& m);
std::vector<std::uint8_t> Encode(const RequestReports& m);
std::vector<std::uint8_t> Encode(const ReportList& m);
std::vector<std::uint8_t> Encode(const UpdateReport& m);
bool Decode(std::span<const std::uint8_t> data, OpenedReports& m);
bool Decode(std::span<const std::uint8_t> data, SubmitReport& m);
bool Decode(std::span<const std::uint8_t> data, RequestReports& m);
bool Decode(std::span<const std::uint8_t> data, ReportList& m);
bool Decode(std::span<const std::uint8_t> data, UpdateReport& m);

struct FinishTalk {
    std::string npc;
};
struct StartChop {
    std::uint32_t tree = 0;
};
struct StopChop {};
struct StartSmelt {};
struct StopSmelt {};
std::vector<std::uint8_t> Encode(const StartSmelt& m);
std::vector<std::uint8_t> Encode(const StopSmelt& m);
bool Decode(std::span<const std::uint8_t> data, StartSmelt& m);
bool Decode(std::span<const std::uint8_t> data, StopSmelt& m);

struct StartFish {};
struct StopFish {};
std::vector<std::uint8_t> Encode(const StartFish& m);
std::vector<std::uint8_t> Encode(const StopFish& m);
bool Decode(std::span<const std::uint8_t> data, StartFish& m);
bool Decode(std::span<const std::uint8_t> data, StopFish& m);

struct StartCook {};
struct StopCook {};
std::vector<std::uint8_t> Encode(const StartCook& m);
std::vector<std::uint8_t> Encode(const StopCook& m);
bool Decode(std::span<const std::uint8_t> data, StartCook& m);
bool Decode(std::span<const std::uint8_t> data, StopCook& m);

struct ExamineThing {
    std::string id;
};
std::vector<std::uint8_t> Encode(const ExamineThing& m);
bool Decode(std::span<const std::uint8_t> data, ExamineThing& m);

struct EatItem {
    std::uint8_t bagSlot = 0;
};
std::vector<std::uint8_t> Encode(const EatItem& m);
bool Decode(std::span<const std::uint8_t> data, EatItem& m);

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
struct DevSetupMessage {
    game::DevSetup setup;
};
struct Progress {
    game::Character character;
};
struct GameEvents {
    game::Events events;
};
struct TreeStates {
    std::vector<std::uint32_t> felled;
};
// Every item with a market price (the rest are at their base value).
struct MarketPrices {
    std::map<std::string, std::int32_t> prices;
};
std::vector<std::uint8_t> Encode(const MarketPrices& m);
bool Decode(std::span<const std::uint8_t> data, MarketPrices& m);

std::vector<std::uint8_t> Encode(const FinishTalk& m);
std::vector<std::uint8_t> Encode(const StartChop& m);
std::vector<std::uint8_t> Encode(const StopChop& m);
std::vector<std::uint8_t> Encode(const DevSetupMessage& m);
std::vector<std::uint8_t> Encode(const Progress& m);
std::vector<std::uint8_t> Encode(const GameEvents& m);
std::vector<std::uint8_t> Encode(const TreeStates& m);
bool Decode(std::span<const std::uint8_t> data, FinishTalk& m);
bool Decode(std::span<const std::uint8_t> data, StartChop& m);
bool Decode(std::span<const std::uint8_t> data, StopChop& m);
bool Decode(std::span<const std::uint8_t> data, DevSetupMessage& m);
// Fills in a new character (quest texts and so on) with the progress in the message.
bool Decode(std::span<const std::uint8_t> data, Progress& m);
bool Decode(std::span<const std::uint8_t> data, GameEvents& m);
bool Decode(std::span<const std::uint8_t> data, TreeStates& m);
std::vector<std::uint8_t> Encode(const EntityLeave& m);
std::vector<std::uint8_t> Encode(const Goodbye& m);

// The type of a received message, or nothing if it's empty or unknown.
std::optional<MessageType> PeekType(std::span<const std::uint8_t> data);

// Each returns false if the data is not a well-formed message of that type.
bool Decode(std::span<const std::uint8_t> data, Hello& m);
bool Decode(std::span<const std::uint8_t> data, Welcome& m);
bool Decode(std::span<const std::uint8_t> data, Reject& m);
bool Decode(std::span<const std::uint8_t> data, Input& m);
bool Decode(std::span<const std::uint8_t> data, PlayerState& m);
bool Decode(std::span<const std::uint8_t> data, Snapshot& m);
bool Decode(std::span<const std::uint8_t> data, EntityEnter& m);
bool Decode(std::span<const std::uint8_t> data, EntityLeave& m);
bool Decode(std::span<const std::uint8_t> data, Goodbye& m);

} // namespace mv::net
