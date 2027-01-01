#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Chat.h"

#include <algorithm>

namespace mv {

void WorldServer::Community::HandleChat(Player& player, const net::ChatSay& say)
{
    constexpr double kChatBurst = 4.0, kChatRefillSeconds = 1.5;
    const std::string text = game::CleanChat(say.text);
    if (text.empty()) return;
    // Staff dealing with trouble aren't made to wait between commands.
    if (player.role != game::Role::Player && (m_server.m_guard.TryCommand(player, text) || TryTestCommand(player, text))) return;
    player.chatTokens = std::min(kChatBurst, player.chatTokens + (m_server.m_time - player.chatRefilledAt) / kChatRefillSeconds);
    player.chatRefilledAt = m_server.m_time;
    if (player.chatTokens < 1.0) {
        Tell(player, "You're speaking too quickly. Wait a moment.");
        return;
    }
    player.chatTokens -= 1.0;

    // Intercept commands before public chat, database chat history and quest credit.
    if (text == "/weather" || text.starts_with("/weather ")) {
        if (player.role != game::Role::Admin) {
            Tell(player, "Only administrators can change or inspect the weather.");
            return;
        }
        const auto reply = m_server.m_weather.Command(std::string_view(text).substr(8), m_server.m_time);
        if (reply.changed) {
            MV_INFO("[admin] {} requested {} -> {}", player.name, text, reply.text);
            m_server.BroadcastWeather();
        }
        Tell(player, reply.text);
        return;
    }
    if (m_server.m_guard.TryCommand(player, text) || TryTestCommand(player, text)) return;
    if (!game::CanChat(player.character)) {
        Tell(player, "Complete Speak Up to use general chat.");
        return;
    }
    player.watch.Active(m_server.m_guard.Now());
    MV_INFO("[chat] {}: {}", player.name, text);
    if (m_server.m_db) {
        m_server.m_db->Post([id = player.persistence.Id(), name = player.name, text](Database& db) -> DatabaseWorker::Reply {
            store::LogChat(db, id, name, static_cast<int>(net::ChatChannel::Say), text);
            return {};
        });
    }
    // Everyone in the world hears it (the island is small; nearby-only speech can come with bigger places).
    const std::vector<std::uint8_t> line = net::Encode(net::ChatLine{net::ChatChannel::Say, player.name, text});
    for (const auto& [peer, id] : m_server.m_sessions.Peers()) {
        m_server.m_net.Send(peer, net::Channel::Reliable, line);
    }
    if (game::CreditChat(player.character)) {
        m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    }
}

void WorldServer::Community::Tell(const Player& player, const std::string& text)
{
    m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::ChatLine{net::ChatChannel::System, "", text}));
}

void WorldServer::Community::TellStaff(const std::string& text)
{
    for (const auto& [id, staff] : m_server.m_players) {
        if (staff.peer != 0 && staff.role != game::Role::Player) Tell(staff, text);
    }
}

void WorldServer::Community::ShowStaffReports()
{
    for (const auto& [id, staff] : m_server.m_players) {
        if (staff.peer != 0 && staff.role != game::Role::Player) SendReports(id);
    }
}

bool WorldServer::Community::TryHandle(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data)
{
    const auto malformed = [&] { m_server.m_guard.Caught(player, anticheat::Offence::BadMessage); };
    switch (type) {
    case net::MessageType::ChatSay: {
        net::ChatSay say;
        if (net::Decode(data, say)) HandleChat(player, say);
        else malformed();
        return true;
    }
    case net::MessageType::OpenedReports: {
        net::OpenedReports m;
        if (!net::Decode(data, m)) {
            malformed();
        } else if (game::CanReport(player.character) && game::CreditOpenReports(player.character)) {
            m_server.m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        }
        return true;
    }
    case net::MessageType::SubmitReport: {
        net::SubmitReport report;
        if (net::Decode(data, report)) Submit(player, report);
        else malformed();
        return true;
    }
    case net::MessageType::RequestReports: {
        net::RequestReports request;
        if (!net::Decode(data, request)) {
            malformed();
        } else if (player.role == game::Role::Player) {
            MV_WARN("{} asked for the reports without being staff", player.name);
            m_server.m_guard.Caught(player, anticheat::Offence::Forbidden);
        } else {
            SendReports(player.id);
        }
        return true;
    }
    case net::MessageType::UpdateReport: {
        net::UpdateReport report;
        if (net::Decode(data, report)) Update(player, report);
        else malformed();
        return true;
    }
    default:
        return false;
    }
}

void WorldServer::Community::Submit(Player& player, const net::SubmitReport& m)
{
    constexpr double kReportGapSeconds = 30.0;
    if (!game::CanReport(player.character)) {
        MV_WARN("{} tried to report someone before Keeping the Peace", player.name);
        return;
    }
    const std::string description = game::CleanReportText(m.description);
    const std::string reported = game::TidyName(m.reported);
    if (description.empty() || reported.empty()) {
        Tell(player, "A report needs the player's name and what happened.");
        return;
    }
    if (!m_server.m_db) {
        Tell(player, "Reports can't be sent on this server (it has no database).");
        return;
    }
    if (m_server.m_time - player.lastReportAt < kReportGapSeconds) {
        Tell(player, "You've just sent a report. Wait a little before sending another.");
        return;
    }
    player.lastReportAt = m_server.m_time;
    MV_INFO("[report] {} reported {} ({})", player.name, reported, game::ReportCategoryName(m.category));
    auto alive = m_server.m_alive;
    m_server.m_db->Post([this, alive, id = player.id, characterId = player.persistence.Id(), name = player.name, reported, category = m.category,
                   description](Database& db) -> DatabaseWorker::Reply {
        const store::ReportResult result = store::FileReport(db, characterId, name, reported, category, description);
        return [this, alive, id, reported, result] {
            if (!*alive) return;
            const auto it = m_server.m_players.find(id);
            if (it == m_server.m_players.end() || it->second.peer == 0) return;
            switch (result) {
            case store::ReportResult::Filed:
                Tell(it->second, "Thank you. Your report about " + reported + " has been sent to the staff.");
                // Staff in the world see it straight away.
                ShowStaffReports();
                break;
            case store::ReportResult::NoSuchCharacter: Tell(it->second, "There's no one called " + reported + "."); it->second.lastReportAt = -1000.0; break;
            case store::ReportResult::Yourself: Tell(it->second, "You can't report yourself."); it->second.lastReportAt = -1000.0; break;
            case store::ReportResult::Failed: Tell(it->second, "Your report couldn't be sent. Please try again later."); it->second.lastReportAt = -1000.0; break;
            }
        };
    });
}

void WorldServer::Community::Update(Player& player, const net::UpdateReport& m)
{
    if (player.role == game::Role::Player) {
        MV_WARN("{} tried to change a report without being staff", player.name);
        m_server.m_guard.Caught(player, anticheat::Offence::Forbidden);
        return;
    }
    if (!m_server.m_db) return;
    const std::string note = game::CleanReportText(m.note);
    MV_INFO("[report] {} set report {} to {}", player.name, m.id, game::ReportStatusName(m.status));
    auto alive = m_server.m_alive;
    m_server.m_db->Post([this, alive, id = player.id, staffName = player.name, m, note](Database& db) -> DatabaseWorker::Reply {
        const bool ok = store::UpdateReport(db, m.id, m.status, note, staffName);
        return [this, alive, id, ok, report = m.id] {
            if (!*alive) return;
            const auto it = m_server.m_players.find(id);
            if (it == m_server.m_players.end() || it->second.peer == 0) return;
            Tell(it->second, ok ? "Report #" + std::to_string(report) + " saved." : "Report #" + std::to_string(report) + " couldn't be saved.");
            SendReports(id);
        };
    });
}

void WorldServer::Community::SendReports(std::uint32_t playerId)
{
    if (!m_server.m_db) {
        const auto it = m_server.m_players.find(playerId);
        if (it != m_server.m_players.end()) m_server.m_net.Send(it->second.peer, net::Channel::Reliable, net::Encode(net::ReportList{}));
        return;
    }
    auto alive = m_server.m_alive;
    m_server.m_db->Post([this, alive, playerId](Database& db) -> DatabaseWorker::Reply {
        net::ReportList list{store::ListReports(db, net::kMaxReportsListed)};
        return [this, alive, playerId, list = std::move(list)] {
            if (!*alive) return;
            const auto it = m_server.m_players.find(playerId);
            if (it == m_server.m_players.end() || it->second.peer == 0 || it->second.role == game::Role::Player) return;
            m_server.m_net.Send(it->second.peer, net::Channel::Reliable, net::Encode(list));
        };
    });
}

} // namespace mv
