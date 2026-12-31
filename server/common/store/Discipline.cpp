#include "Store.h"

#include "store/StoreHelpers.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/net/Transport.h"

#include <sodium.h>

#include <chrono>

// Staff ranks, suspensions, and the record of cheating.
namespace mv::store {

namespace {

const std::string kWhen = "to_char(expires_at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI') || ' UTC'";

} // namespace

bool SetRole(Database& db, const std::string& characterName, game::Role role)
{
    const Database::Result r = db.Exec("UPDATE characters SET role = $2 WHERE name_key = lower($1) RETURNING id",
        {game::TidyName(characterName), Str(std::int64_t{static_cast<int>(role)})});
    return r.Ok() && r.Rows() == 1;
}

std::optional<std::string> Suspended(Database& db, std::int64_t accountId)
{
    // The longest one, if there are several.
    const Database::Result r = db.Exec("SELECT reason, " + kWhen + " FROM account_suspensions WHERE account_id = $1 AND " + kInForce +
        " ORDER BY expires_at DESC NULLS FIRST LIMIT 1", {Str(accountId)});
    if (!r.Ok()) {
        MV_ERROR("Couldn't check account {} for suspensions: {}", accountId, r.Error());
        return std::nullopt;
    }
    if (!r.Rows()) return "";
    return (r.IsNull(0, 1) ? std::string("This account is suspended.") : "This account is suspended until " + r.Text(0, 1) + ".") +
        " Reason: " + r.Text(0, 0);
}

namespace {

struct Owner {
    SuspendResult result;
    std::int64_t highestRole = 0; // of any of the account's characters
};

Owner FindOwner(Database& db, const std::string& characterName)
{
    Owner owner;
    const Database::Result r = db.Exec("SELECT c.account_id, c.name, (SELECT max(role) FROM characters WHERE account_id = c.account_id) "
        "FROM characters c WHERE name_key = lower($1)", {game::TidyName(characterName)});
    if (!r.Ok()) return owner;
    if (!r.Rows()) {
        owner.result.status = SuspendResult::Status::NoSuchCharacter;
        return owner;
    }
    owner.result.accountId = r.Int(0, 0);
    owner.result.name = r.Text(0, 1);
    owner.highestRole = r.Int(0, 2);
    return owner;
}

} // namespace

SuspendResult Suspend(Database& db, const std::string& characterName, std::int64_t minutes, const std::string& reason,
    const std::string& staffName, game::Role staffRole)
{
    Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return owner.result;
    if (owner.highestRole >= static_cast<std::int64_t>(staffRole)) {
        owner.result.status = SuspendResult::Status::NotAllowed;
        return owner.result;
    }
    const bool ok = db.Transaction([&](Database& d) {
        const std::string account = Str(owner.result.accountId);
        const Database::Result r = d.Exec("INSERT INTO account_suspensions (account_id, reason, issued_by, expires_at) "
            "VALUES ($1, $2, $3, CASE WHEN $4::bigint > 0 THEN now() + $4::bigint * interval '1 minute' END) RETURNING " + kWhen,
            {account, reason, staffName, Str(minutes)});
        if (!r.Ok() || !d.Exec("DELETE FROM login_tickets WHERE account_id = $1", {account}).Ok()) return false;
        owner.result.until = r.IsNull(0, 0) ? "" : r.Text(0, 0);
        return true;
    });
    owner.result.status = ok ? SuspendResult::Status::Done : SuspendResult::Status::Failed;
    if (!ok) MV_ERROR("Couldn't suspend the account of {}", owner.result.name);
    return owner.result;
}

SuspendResult LiftSuspension(Database& db, const std::string& characterName, const std::string& staffName)
{
    Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return owner.result;
    const Database::Result r = db.Exec("UPDATE account_suspensions SET lifted_by = $2, lifted_at = now() WHERE account_id = $1 AND " +
        kInForce + " RETURNING id", {Str(owner.result.accountId), staffName});
    owner.result.status = !r.Ok() ? SuspendResult::Status::Failed : r.Rows() ? SuspendResult::Status::Done : SuspendResult::Status::NotSuspended;
    return owner.result;
}

bool LogCheat(Database& db, std::int64_t accountId, std::int64_t characterId, const std::string& name, CheatAction action, const std::string& detail)
{
    const auto id = [](std::int64_t v) { return v > 0 ? std::optional(Str(v)) : std::nullopt; };
    const Database::Result r = db.Exec("INSERT INTO cheat_log (account_id, character_id, character_name, action, detail) VALUES ($1, $2, $3, $4, $5)",
        {id(accountId), id(characterId), name, Str(std::int64_t{static_cast<int>(action)}), detail});
    if (!r.Ok()) MV_ERROR("Couldn't record what the anti-cheat did about {}: {}", name, r.Error());
    return r.Ok();
}

Removal NewRemoval(std::int64_t account, std::int64_t character, const std::string& name, const std::string& detail)
{
    std::uint8_t bytes[16];
    randombytes_buf(bytes, sizeof(bytes));
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return {net::ToHex(bytes), account, character, std::chrono::duration_cast<std::chrono::microseconds>(now).count(), name, detail};
}

RemovalResult RecordRemoval(Database& db, const Removal& event)
{
    using enum RemovalResult;
    bool suspended = false;
    const bool ok = db.Transaction([&](Database& d) {
        const auto account = Str(event.account);
        // Serialize the count and decision across characters, even when two jobs arrive together.
        const auto lock = d.Exec("SELECT id FROM accounts WHERE id = $1 FOR UPDATE", {account});
        if (!lock.Ok()) return false;
        // A character may have been deleted before recovery. Never resolve it by a reused name.
        const auto added = d.Exec(
            "INSERT INTO cheat_log (removal_id, account_id, character_id, character_name, action, detail, created_at) "
            "VALUES ($1, (SELECT id FROM accounts WHERE id=$2), (SELECT id FROM characters WHERE id=$3 AND account_id=$2), "
            "$4, $5, $6, to_timestamp($7::double precision / 1000000)) ON CONFLICT (removal_id) DO NOTHING RETURNING id",
            {event.id, account, Str(event.character), event.name, Str(std::int64_t{static_cast<int>(CheatAction::Kicked)}),
                event.detail, Str(event.occurredMicros)});
        if (!added.Ok()) return false;
        if (!added.Rows()) {
            // A lost acknowledgement must neither repeat a penalty nor revive a lifted one.
            const auto prior = d.Exec("SELECT 1 FROM account_suspensions WHERE removal_id=$1 AND account_id=$2 AND " +
                kInForce, {event.id, account});
            suspended = prior.Rows() != 0;
            return prior.Ok();
        }
        const auto penalty = d.Exec(
            "INSERT INTO account_suspensions (account_id, reason, issued_by, expires_at, removal_id) "
            "SELECT $1::bigint, 'Repeatedly removed by the anti-cheat system.', 'Anti-cheat', now() + interval '1 day', $2 "
            "WHERE (SELECT count(*) FROM cheat_log WHERE account_id=$1 AND action=$3 AND created_at > now() - interval '1 day' "
            "AND created_at > COALESCE((SELECT max(created_at) FROM account_suspensions WHERE account_id=$1), '-infinity')) >= $4 "
            "RETURNING id", {account, event.id, Str(std::int64_t{static_cast<int>(CheatAction::Kicked)}), Str(std::int64_t{kKicksBeforeSuspension})});
        if (!penalty.Ok()) return false;
        suspended = penalty.Rows() != 0;
        return !suspended || d.Exec("DELETE FROM login_tickets WHERE account_id=$1", {account}).Ok();
    });
    if (!ok) return Failed;
    return suspended ? Suspended : Recorded;
}

bool FileRemovalReport(Database& db, const std::string& id)
{
    // The report has its own retry boundary. Preserve staff edits on replay.
    const auto result = db.Exec(
        "INSERT INTO reports (removal_id, reporter_name, reported_id, reported_name, category, description, created_at) "
        "SELECT removal_id, 'Anti-cheat', character_id, character_name, $2, 'Removed automatically: ' || detail, created_at "
        "FROM cheat_log WHERE removal_id=$1 ON CONFLICT (removal_id) DO NOTHING",
        {id, Str(std::int64_t{static_cast<int>(game::ReportCategory::Cheating)})});
    return result.Ok();
}

std::optional<std::vector<std::string>> CheatRecord(Database& db, const std::string& characterName, std::size_t limit)
{
    const Owner owner = FindOwner(db, characterName);
    if (!owner.result.accountId) return std::nullopt;
    const Database::Result r = db.Exec(
        "SELECT to_char(at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI') || ' ' || line FROM ("
        " SELECT created_at AS at, character_name || (CASE action WHEN 0 THEN ' flagged: ' WHEN 1 THEN ' removed: ' WHEN 2 THEN ' to review: '"
        "  ELSE ' kicked by staff: ' END) || detail AS line FROM cheat_log WHERE account_id = $1"
        " UNION ALL"
        " SELECT created_at, 'suspended by ' || issued_by || (CASE WHEN expires_at IS NULL THEN ' for good' ELSE ' until ' || " + kWhen + " END)"
        "  || (CASE WHEN lifted_by IS NULL THEN '' ELSE ' (lifted by ' || lifted_by || ')' END) || ': ' || reason"
        "  FROM account_suspensions WHERE account_id = $1"
        ") entries ORDER BY at DESC LIMIT $2", {Str(owner.result.accountId), Str(static_cast<std::int64_t>(limit))});
    if (!r.Ok()) return std::nullopt;
    std::vector<std::string> lines;
    for (int i = 0; i < r.Rows(); ++i) lines.push_back(r.Text(i, 0));
    return lines;
}

} // namespace mv::store
