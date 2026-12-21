#pragma once

// Accounts and characters in the database. Each function runs on the database thread (see DatabaseWorker).

#include "Database.h"

#include "miravelle/shared/game/Accounts.h"
#include "miravelle/shared/game/Game.h"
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
};
AccountResult CreateAccount(Database& db, const std::string& email, const std::string& password);
AccountResult Login(Database& db, const std::string& email, const std::string& password);

struct CharacterSummary {
    std::int64_t id = 0;
    std::string name;
    game::Appearance appearance;
    int level = 1;
    std::uint8_t gear = 0; // what they're wearing and holding, as game::PackGear has it (for the character select preview)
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

// Makes a character a Mod, an Admin, or a player again. False if there's no character by that name.
bool SetRole(Database& db, const std::string& characterName, game::Role role);

} // namespace mv::store
