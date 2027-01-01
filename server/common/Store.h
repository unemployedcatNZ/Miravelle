#pragma once

// Accounts and characters in the database. Each function runs on the database thread (see DatabaseWorker).

#include "Database.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/game/Gear.h"
#include "miravelle/shared/net/Protocol.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mv::store {

// Creates or updates the tables to the newest layout. Safe to run every time a server starts.
bool Migrate(Database& db);

struct AccountResult {
    std::int64_t accountId = 0; // 0: failed
    std::string error;          // why, for the player
    bool suspended = false;     // the password was right, but the account may not play
};
AccountResult CreateAccount(Database& db, const std::string& email, const std::string& password);
AccountResult Login(Database& db, const std::string& email, const std::string& password);

struct CharacterSummary {
    std::int64_t id = 0;
    std::string name;
    game::Appearance appearance;
    int level = 1;
    game::PackedGear gear = 0; // what they're wearing and holding, as game::PackGear has it (for the character select preview)
};
std::optional<std::vector<CharacterSummary>> ListCharacters(Database& db, std::int64_t accountId);

struct CreateResult {
    std::int64_t characterId = 0; // 0: failed
    std::string error;
};
CreateResult CreateCharacter(Database& db, std::int64_t accountId, const std::string& name, game::Appearance appearance);
enum class DeleteResult { Deleted, InUse, Failed };
DeleteResult DeleteCharacter(Database& db, std::int64_t accountId, std::int64_t characterId);

// A one-time ticket that lets this account into the world as this character, for the next couple of minutes.
// Only a hash of it is stored, so the database alone is no use to anyone wanting to log in.
std::string IssueTicket(Database& db, std::int64_t accountId, std::int64_t characterId);

struct SavedCharacter {
    std::int64_t id = 0;
    std::int64_t accountId = 0;
    std::string name;
    game::Appearance appearance;
    game::Character character = game::NewCharacter();
    std::optional<glm::vec3> position; // none: never been in the world
    float yaw = 0.0f;
    std::string session;
    std::int64_t sequence = 0;
    game::Role role = game::Role::Player;
};
// Uses up a ticket and loads its character. Nothing if the ticket is unknown, used or expired.
std::optional<SavedCharacter> RedeemTicket(Database& db, const std::string& ticket);
std::optional<SavedCharacter> LoadCharacter(Database& db, std::int64_t characterId);
enum class Admission { Claimed, AlreadyHeld, Failed };
Admission ClaimCharacter(Database& db, std::int64_t id, std::string* session = nullptr);
bool ReleaseCharacter(Database& db, std::int64_t id);
// Also used before admitting a character loaded under an earlier item catalogue.
bool ValidCharacterItems(const SavedCharacter& saved);
bool SaveCharacter(Database& db, const SavedCharacter& saved, bool leaving = false);

// Owned by one world session. Only the serial database worker reads or advances this baseline.
class SaveHistory {
public:
    bool Write(Database& db, const std::shared_ptr<const SavedCharacter>& snapshot, bool leaving = false);

private:
    std::shared_ptr<const SavedCharacter> m_confirmed;
};

// Keeps a line of chat in the database (characterId 0 for a guest).
bool LogChat(Database& db, std::int64_t characterId, const std::string& name, int channel, const std::string& message);

// Stores a report about another character (reporterId 0 for a guest).
enum class ReportResult { Filed, NoSuchCharacter, Yourself, Failed };
ReportResult FileReport(Database& db, std::int64_t reporterId, const std::string& reporterName, const std::string& reportedName,
    game::ReportCategory category, const std::string& description);
// The newest reports, open ones first.
std::vector<net::ReportEntry> ListReports(Database& db, std::size_t limit);
// A Mod or Admin changing a report. False if there's no such report.
bool UpdateReport(Database& db, std::int64_t id, game::ReportStatus status, const std::string& note, const std::string& staffName);

// Market prices: every item that has one (nothing if the database couldn't be read); setting one; going back to the
// item's base value.
std::optional<std::map<std::string, std::int32_t>> LoadPrices(Database& db);
bool SavePrice(Database& db, const std::string& item, std::int32_t price);
bool ClearPrice(Database& db, const std::string& item);

// Makes an account a Mod, an Admin, or a player again, and so every character on it, now and later.
// False if there's no account with that email.
bool SetRole(Database& db, const std::string& email, game::Role role);

// ---- Suspensions and the cheating record ----
// Suspensions belong to the account, so they cover all its characters.

// Why this account may not play, for the player to read; empty if it may. Nothing if the database couldn't be read.
std::optional<std::string> Suspended(Database& db, std::int64_t accountId);

struct SuspendResult {
    enum class Status { Done, NoSuchCharacter, NotAllowed, NotSuspended, Failed } status = Status::Failed;
    std::int64_t accountId = 0;
    std::string name;  // the character, spelled as they spell it
    std::string until; // empty: for good
};
// Suspends the account a character belongs to. `minutes`: 0 for good. Staff can't suspend an account ranked
// as high as their own. Tickets it holds stop working.
SuspendResult Suspend(Database& db, const std::string& characterName, std::int64_t minutes, const std::string& reason,
    const std::string& staffName, game::Role staffRole);
SuspendResult LiftSuspension(Database& db, const std::string& characterName, const std::string& staffName);

// What the anti-cheat (or staff) did about someone. `accountId` and `characterId` 0 for guests.
enum class CheatAction { Flagged, Kicked, Review, StaffKick };
bool LogCheat(Database& db, std::int64_t accountId, std::int64_t characterId, const std::string& name, CheatAction action, const std::string& detail);
// After an automatic kick: suspends the account for a day if it has been kicked this often in the last one.
inline constexpr int kKicksBeforeSuspension = 3;
struct Removal {
    std::string id; // 16 random bytes in hex, generated once before journaling
    std::int64_t account, character, occurredMicros;
    std::string name, detail;
};
Removal NewRemoval(std::int64_t account, std::int64_t character, const std::string& name, const std::string& detail);
enum class RemovalResult { Failed, Recorded, Suspended };
RemovalResult RecordRemoval(Database& db, const Removal& event);
bool FileRemovalReport(Database& db, const std::string& id);

// The newest entries about a character's account, suspensions included, one line each. Nothing if there's no such
// character (or the database couldn't be read).
std::optional<std::vector<std::string>> CheatRecord(Database& db, const std::string& characterName, std::size_t limit);

} // namespace mv::store
