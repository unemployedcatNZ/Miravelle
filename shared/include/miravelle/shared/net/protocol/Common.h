#pragma once

// What every message shares: the protocol version, its limits, and the list of message types.

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/DevSetup.h"
#include "miravelle/shared/game/GroundItems.h"
#include "miravelle/shared/game/ItemTransfers.h"
#include "miravelle/shared/game/QuestProgress.h"

#include <cstdint>
#include <optional>
#include <span>

namespace mv::net {

inline constexpr std::uint32_t kProtocolVersion = 36;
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

// The type of a received message, or nothing if it's empty or unknown.
std::optional<MessageType> PeekType(std::span<const std::uint8_t> data);

} // namespace mv::net
