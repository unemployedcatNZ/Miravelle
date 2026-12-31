#include "Store.h"

#include "store/StoreHelpers.h"

#include "miravelle/shared/Log.h"

#include <algorithm>

// The chat log, and reports about players.
namespace mv::store {

bool LogChat(Database& db, std::int64_t characterId, const std::string& name, int channel, const std::string& message)
{
    const Database::Result r = characterId > 0
        ? db.Exec("INSERT INTO chat_messages (character_id, character_name, channel, message) VALUES ($1, $2, $3, $4)",
              {Str(characterId), name, Str(std::int64_t{channel}), message})
        : db.Exec("INSERT INTO chat_messages (character_name, channel, message) VALUES ($1, $2, $3)",
              {name, Str(std::int64_t{channel}), message});
    if (!r.Ok()) MV_ERROR("Couldn't log chat from {}: {}", name, r.Error());
    return r.Ok();
}

ReportResult FileReport(Database& db, std::int64_t reporterId, const std::string& reporterName, const std::string& reportedName,
    game::ReportCategory category, const std::string& description)
{
    const Database::Result who = db.Exec("SELECT id, name FROM characters WHERE name_key = lower($1)", {game::TidyName(reportedName)});
    if (!who.Ok()) return ReportResult::Failed;
    if (who.Rows() == 0) return ReportResult::NoSuchCharacter;
    const std::int64_t reportedId = who.Int(0, 0);
    if (reportedId == reporterId) return ReportResult::Yourself;
    std::vector<std::optional<std::string>> params{std::nullopt, reporterName, Str(reportedId), who.Text(0, 1),
        Str(std::int64_t{static_cast<int>(category)}), description};
    if (reporterId > 0) params[0] = Str(reporterId);
    const Database::Result r = db.Exec(
        "INSERT INTO reports (reporter_id, reporter_name, reported_id, reported_name, category, description) VALUES ($1, $2, $3, $4, $5, $6)", params);
    if (!r.Ok()) {
        MV_ERROR("Couldn't file a report from {}: {}", reporterName, r.Error());
        return ReportResult::Failed;
    }
    return ReportResult::Filed;
}

std::vector<net::ReportEntry> ListReports(Database& db, std::size_t limit)
{
    std::vector<net::ReportEntry> out;
    // Open ones first, then those being looked at, then the rest; newest first within each.
    const Database::Result r = db.Exec(
        "SELECT id, reporter_name, reported_name, category, status, description, staff_note, COALESCE(handled_by, ''),"
        " to_char(created_at, 'YYYY-MM-DD HH24:MI'), COALESCE(to_char(updated_at, 'YYYY-MM-DD HH24:MI'), '')"
        " FROM reports ORDER BY CASE status WHEN 0 THEN 0 WHEN 1 THEN 1 ELSE 2 END, created_at DESC LIMIT $1",
        {Str(static_cast<std::int64_t>(limit))});
    if (!r.Ok()) {
        MV_ERROR("Couldn't list reports: {}", r.Error());
        return out;
    }
    for (int i = 0; i < r.Rows(); ++i) {
        net::ReportEntry e;
        e.id = r.Int(i, 0);
        e.reporter = r.Text(i, 1);
        e.reported = r.Text(i, 2);
        e.category = static_cast<game::ReportCategory>(std::clamp<std::int64_t>(r.Int(i, 3), 0, game::kReportCategoryCount - 1));
        e.status = static_cast<game::ReportStatus>(std::clamp<std::int64_t>(r.Int(i, 4), 0, game::kReportStatusCount - 1));
        e.description = r.Text(i, 5);
        e.note = r.Text(i, 6);
        e.handledBy = r.Text(i, 7);
        e.created = r.Text(i, 8);
        e.updated = r.Text(i, 9);
        out.push_back(std::move(e));
    }
    return out;
}

bool UpdateReport(Database& db, std::int64_t id, game::ReportStatus status, const std::string& note, const std::string& staffName)
{
    const Database::Result r = db.Exec(
        "UPDATE reports SET status = $2, staff_note = $3, handled_by = $4, updated_at = now() WHERE id = $1 RETURNING id",
        {Str(id), Str(std::int64_t{static_cast<int>(status)}), note, staffName});
    if (!r.Ok()) MV_ERROR("Couldn't update report {}: {}", id, r.Error());
    return r.Ok() && r.Rows() == 1;
}

} // namespace mv::store
