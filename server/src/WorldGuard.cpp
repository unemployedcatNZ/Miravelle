#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Reports.h"

#include <algorithm>
#include <charconv>

// What the world does about cheating (AntiCheat.h decides who's doing it), and the staff commands for dealing with people.

namespace mv {

namespace {

constexpr const char* kAntiCheat = "Anti-cheat";
// Says nothing about what was noticed: that would only help someone work around it.
constexpr const char* kRemoved = "You were removed by the anti-cheat system. If you think this is a mistake, please contact support.";
constexpr std::size_t kRecordLines = 8;
constexpr std::size_t kMaxStaffReason = 120;
constexpr std::int64_t kMinutesPerDay = 24 * 60;
constexpr std::int64_t kMaxModMinutes = 7 * kMinutesPerDay, kMaxAdminMinutes = 365 * kMinutesPerDay;

// Takes the next word off the front of `text`. "Quotes" keep a name with spaces together.
std::string NextWord(std::string_view& text)
{
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    const bool quoted = !text.empty() && text.front() == '"';
    if (quoted) text.remove_prefix(1);
    const std::size_t end = std::min(text.find(quoted ? '"' : ' '), text.size());
    std::string word(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    return word;
}

// "30m", "12h" or "7d", in minutes. 0 if it isn't one.
std::int64_t ParseMinutes(const std::string& text)
{
    std::int64_t count = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
    if (error != std::errc{} || end + 1 != text.data() + text.size() || count <= 0 || count > 1000000) return 0;
    switch (*end) {
    case 'm': return count;
    case 'h': return count * 60;
    case 'd': return count * kMinutesPerDay;
    default: return 0;
    }
}

} // namespace

double WorldServer::Guard::Now() const
{
    // Real time, since that's what players' computers go by: a server that falls behind mustn't make everyone look fast.
    // Simulated time only runs ahead of it in tests that tick without waiting.
    return std::max(m_server.m_time, std::chrono::duration<double>(Clock::now() - m_started).count());
}

bool WorldServer::Guard::Allow(Player& player, net::MessageType type)
{
    return player.watch.Allow(type == net::MessageType::Input, Now());
}

void WorldServer::Guard::Caught(Player& player, anticheat::Offence offence)
{
    player.watch.Add(offence, Now());
}

void WorldServer::Guard::Record(const Player& player, store::CheatAction action, const std::string& detail)
{
    if (!m_server.m_db) return;
    m_server.m_db->Post([account = player.accountId, character = player.persistence.Id(), name = player.name, action, detail](Database& db)
        -> DatabaseWorker::Reply {
        store::LogCheat(db, account, character, name, action, detail);
        return {};
    });
}

// Something for staff to look into: it joins the players' own reports, so it waits there if nobody's on.
void WorldServer::Guard::File(const Player& player, const std::string& detail)
{
    if (!m_server.m_db || player.persistence.Id() == 0) return;
    m_server.m_db->Post([this, alive = m_server.m_alive, name = player.name, detail](Database& db) -> DatabaseWorker::Reply {
        store::FileReport(db, 0, kAntiCheat, name, game::ReportCategory::Cheating, game::CleanReportText(detail));
        return [this, alive] {
            if (*alive) m_server.m_community.ShowStaffReports();
        };
    });
}

void WorldServer::Guard::Enforce()
{
    const double now = Now();
    std::vector<std::uint32_t> removals; // afterwards, since removing someone changes the list
    for (auto& [id, player] : m_server.m_players) {
        // Explicit stops, movement, combat and disconnects can all clear work timers.
        if (player.chop.tree < 0 && !player.smelt.active && !player.fish.active && !player.cook.active) player.watch.InterruptWork();
        if (const auto review = player.watch.TakeReview()) {
            MV_WARN("[anticheat] {}: {}", player.name, *review);
            Record(player, store::CheatAction::Review, *review);
            File(player, *review);
            m_server.m_community.TellStaff("[Anti-cheat] " + player.name + ": " + *review);
        }
        switch (player.watch.Judge(now)) {
        case anticheat::Watch::Verdict::None:
            break;
        case anticheat::Watch::Verdict::Flag:
            MV_WARN("[anticheat] {} flagged: {}", player.name, player.watch.Summary());
            Record(player, store::CheatAction::Flagged, player.watch.Summary());
            m_server.m_community.TellStaff("[Anti-cheat] Watching " + player.name + ": " + player.watch.Summary() + ".");
            break;
        case anticheat::Watch::Verdict::Kick:
            removals.push_back(id);
            break;
        }
    }
    for (const std::uint32_t id : removals) {
        const Player& player = m_server.m_players.at(id);
        const std::string summary = player.watch.Summary(), name = player.name;
        MV_WARN("[anticheat] {} removed: {}", name, summary);
        m_server.m_community.TellStaff("[Anti-cheat] Removed " + name + ": " + summary + ".");
        if (m_server.m_db && player.accountId && player.persistence.Id()) {
            const auto event = store::NewRemoval(player.accountId, player.persistence.Id(), name, summary);
            const bool durable = m_server.m_persistence.PublishRemoval(event);
            m_pending.emplace(event.id, PendingRemoval{event, durable});
            if (!durable) MV_ERROR("[anticheat] removal={} only in memory, check journal disk space and permissions", event.id);
            MV_INFO("[anticheat] removal={} pending_removals={} journaled={}", event.id, m_pending.size(), durable);
        } else {
            Record(player, store::CheatAction::Kicked, summary);
        }
        m_server.m_sessions.Kick(id, kRemoved);
    }
    SubmitRemovals(now);
}

void WorldServer::Guard::ResumeReports()
{
    for (const auto& event : m_server.m_persistence.TakePendingReports()) {
        m_pending.emplace(event.id, PendingRemoval{event, true, true});
    }
}

void WorldServer::Guard::SubmitRemovals(double now)
{
    for (auto& [id, pending] : m_pending) {
        if (pending.running || pending.retryAt > now) continue;
        if (!pending.durable && pending.retryAt > 0) {
            pending.durable = m_server.m_persistence.PublishRemoval(pending.event);
        }
        pending.running = true;
        m_server.m_db->Post([this, event = pending.event, recorded = pending.recorded](Database& db) -> DatabaseWorker::Reply {
            using Result = store::RemovalResult;
            const auto result = recorded ? Result::Recorded : store::RecordRemoval(db, event);
            const bool reported = result != Result::Failed && store::FileRemovalReport(db, event.id);
            return [this, key = event.id, result, reported] {
                auto& entry = m_pending.at(key);
                entry.running = false;
                entry.recorded = result != Result::Failed;
                if (*m_server.m_alive && result == Result::Suspended) {
                    MV_WARN("[anticheat] removal={} suspended account={} for a day", key, entry.event.account);
                    m_server.m_community.TellStaff("[Anti-cheat] Suspended " + entry.event.name + " for a day after repeated removals.");
                    RemoveAccount(entry.event.account, kRemoved);
                }
                if (reported && (!entry.durable || m_server.m_persistence.ConfirmRemoval(key))) {
                    m_pending.erase(key);
                    MV_INFO("[anticheat] removal={} confirmed pending_removals={}", key, m_pending.size());
                    if (*m_server.m_alive) m_server.m_community.ShowStaffReports();
                    return;
                }
                entry.retryAt = Now() + 5.0;
                MV_ERROR("[anticheat] removal={} recorded={} reported={} journaled={} pending_removals={} retry_seconds=5",
                    key, entry.recorded, reported, entry.durable, m_pending.size());
            };
        });
    }
}

// Everyone this account has in the world (it may have more than one character here).
void WorldServer::Guard::RemoveAccount(std::int64_t accountId, const std::string& message)
{
    std::vector<std::uint32_t> ids;
    for (const auto& [id, player] : m_server.m_players) {
        if (player.accountId == accountId) ids.push_back(id);
    }
    for (const std::uint32_t id : ids) m_server.m_sessions.Kick(id, message);
}

bool WorldServer::Guard::TryCommand(Player& player, std::string_view text)
{
    std::string_view rest = text;
    const std::string command = NextWord(rest);
    const bool known = command == "/staff" || command == "/kick" || command == "/suspend" || command == "/ban" || command == "/unban" ||
                       command == "/record";
    if (!known) return false;

    Community& community = m_server.m_community;
    const auto tell = [&](const std::string& reply) { community.Tell(player, reply); };
    if (player.role == game::Role::Player) {
        tell("Only staff can use that command.");
        return true;
    }
    if (command == "/staff") {
        tell("/kick <name> [reason]. /record <name>: what the anti-cheat and staff have noted. "
             "/suspend <name> <30m, 12h or 7d> <reason>.");
        if (player.role == game::Role::Admin) {
            tell("/ban <name> <reason>: suspends for good. /unban <name>: ends any suspension.");
            tell("For testing, on yourself: /level <1 to 100>. /choosepath: to the Guild, ready to choose a class.");
        }
        tell("Put a name with spaces in \"quotes\".");
        return true;
    }
    if ((command == "/ban" || command == "/unban") && player.role != game::Role::Admin) {
        tell("Only administrators can do that.");
        return true;
    }

    const std::string name = game::TidyName(NextWord(rest));
    if (name.empty()) {
        tell("Who? Type " + command + " and the character's name. /staff lists the commands.");
        return true;
    }

    if (command == "/kick") {
        const std::string reason = game::CleanText(rest, kMaxStaffReason);
        for (const auto& [id, other] : m_server.m_players) {
            if (game::TidyName(other.name) != name) continue;
            if (other.role >= player.role) {
                tell("You can't remove " + other.name + ".");
                return true;
            }
            MV_INFO("[staff] {} removed {}: {}", player.name, other.name, reason);
            Record(other, store::CheatAction::StaffKick, player.name + (reason.empty() ? "" : ": " + reason));
            tell("Removed " + other.name + ".");
            // `player` is someone else (the roles differ), so it outlives this.
            m_server.m_sessions.Kick(id, "You were removed by staff." + (reason.empty() ? "" : " Reason: " + reason));
            return true;
        }
        tell("There's no one called " + name + " in the world.");
        return true;
    }

    if (!m_server.m_db) {
        tell("This server has no database, so accounts can't be looked up or suspended.");
        return true;
    }
    const auto reply = [this, alive = m_server.m_alive, id = player.id](auto&& act) {
        // Runs back on the world's thread; the staff member may have left by then, but what they asked for still happens.
        return [this, alive, id, act = std::forward<decltype(act)>(act)] {
            if (!*alive) return;
            act([&](const std::string& line) {
                const auto it = m_server.m_players.find(id);
                if (it != m_server.m_players.end() && it->second.peer != 0) m_server.m_community.Tell(it->second, line);
            });
        };
    };
    using Status = store::SuspendResult::Status;

    if (command == "/record") {
        m_server.m_db->Post([reply, name](Database& db) -> DatabaseWorker::Reply {
            return reply([name, record = store::CheatRecord(db, name, kRecordLines)](const auto& say) {
                if (!record) return say("Couldn't find anyone called " + name + ".");
                if (record->empty()) return say("Nothing is recorded about " + name + ".");
                say("Record for " + name + ", newest first:");
                for (const std::string& line : *record) say(game::CleanText(line, net::kMaxChatLength));
            });
        });
        return true;
    }

    if (command == "/unban") {
        m_server.m_db->Post([reply, name, staff = player.name](Database& db) -> DatabaseWorker::Reply {
            const auto result = store::LiftSuspension(db, name, staff);
            if (result.status == Status::Done) MV_INFO("[staff] {} lifted the suspension of {}", staff, result.name);
            return reply([name, result](const auto& say) {
                say(result.status == Status::Done              ? result.name + " may play again."
                    : result.status == Status::NoSuchCharacter ? "There's no one called " + name + "."
                    : result.status == Status::NotSuspended    ? result.name + " isn't suspended."
                                                               : "That couldn't be saved. Please try again.");
            });
        });
        return true;
    }

    std::int64_t minutes = 0; // for good
    if (command == "/suspend") {
        minutes = ParseMinutes(NextWord(rest));
        const bool admin = player.role == game::Role::Admin;
        if (minutes == 0 || minutes > (admin ? kMaxAdminMinutes : kMaxModMinutes)) {
            tell(std::string("For how long? For example: /suspend \"") + name + "\" 12h Spamming. The most is " + (admin ? "365d." : "7d."));
            return true;
        }
    }
    const std::string reason = game::CleanText(rest, kMaxStaffReason);
    if (reason.empty()) {
        tell("Add a reason at the end: the player and other staff will see it.");
        return true;
    }
    m_server.m_db->Post([this, reply, name, minutes, reason, staff = player.name, role = player.role](Database& db) -> DatabaseWorker::Reply {
        const auto result = store::Suspend(db, name, minutes, reason, staff, role);
        if (result.status == Status::Done) MV_INFO("[staff] {} suspended {}: {}", staff, result.name, reason);
        return reply([this, name, result, reason](const auto& say) {
            const std::string until = result.until.empty() ? "for good" : "until " + result.until;
            if (result.status == Status::Done) RemoveAccount(result.accountId, "Your account has been suspended " + until + ". Reason: " + reason);
            say(result.status == Status::Done              ? result.name + "'s account is suspended " + until + "."
                : result.status == Status::NoSuchCharacter ? "There's no one called " + name + "."
                : result.status == Status::NotAllowed      ? "You can't suspend " + result.name + ": that account belongs to staff."
                                                           : "That couldn't be saved. Please try again.");
        });
    });
    return true;
}

} // namespace mv
