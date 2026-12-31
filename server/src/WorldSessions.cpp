#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Market.h"
#include "miravelle/shared/Version.h"

namespace mv {

void WorldServer::Sessions::DisconnectAll()
{
    const auto bye = net::Encode(net::Goodbye{"The server is shutting down."});
    for (const auto& [peer, id] : m_peerToPlayer) {
        m_server.m_net.Send(peer, net::Channel::Reliable, bye);
        m_server.m_net.Disconnect(peer);
    }
    for (const auto peer : m_awaitingTicket) Reject(peer, net::RejectReason::ServerFull, "The world is shutting down.");
    for (const auto& [peer, since] : m_awaitingHello) Reject(peer, net::RejectReason::ServerFull, "The world is shutting down.");
    m_server.m_net.Flush();
}

void WorldServer::Sessions::ServiceShutdown()
{
    // Service reliable disconnects without running simulation or accepting new logins.
    m_server.m_events.clear();
    m_server.m_net.Poll(m_server.m_events);
    for (const auto& event : m_server.m_events) {
        if (event.type == net::NetEvent::Type::Connected) Reject(event.peer, net::RejectReason::ServerFull, "The world is shutting down.");
    }
    m_server.m_net.Flush();
}

void WorldServer::Sessions::Expire()
{
    // Connections that never introduced themselves.
    for (auto it = m_awaitingHello.begin(); it != m_awaitingHello.end();) {
        if (m_server.m_time - it->second > m_server.m_config.helloTimeoutSeconds) {
            MV_INFO("Connection {} said nothing; closing it", it->first);
            m_server.m_net.Disconnect(it->first);
            it = m_awaitingHello.erase(it);
        } else {
            ++it;
        }
    }

    // Characters whose players didn't come back in time.
    std::vector<std::uint32_t> expired;
    for (auto& [id, player] : m_server.m_players) {
        if (player.peer == 0 && m_server.m_time > player.lingerUntil) {
            expired.push_back(id);
        }
    }
    for (const std::uint32_t id : expired) {
        RemovePlayer(id, "didn't reconnect in time");
    }
}

void WorldServer::Sessions::HandleEvent(const net::NetEvent& event)
{
    switch (event.type) {
    case net::NetEvent::Type::Connected:
        MV_INFO("Connection {} from {}", event.peer, m_server.m_net.Address(event.peer));
        m_awaitingHello[event.peer] = m_server.m_time;
        break;

    case net::NetEvent::Type::Disconnected: {
        m_awaitingHello.erase(event.peer);
        m_awaitingTicket.erase(event.peer);
        const auto it = m_peerToPlayer.find(event.peer);
        if (it == m_peerToPlayer.end()) {
            break;
        }
        Player& player = m_server.m_players.at(it->second);
        ++m_server.m_metrics.disconnects;
        m_peerToPlayer.erase(it);
        // Keep the character for a while: if the player reconnects, they carry on where they were.
        player.peer = 0;
        player.queue.clear();
        player.action = net::Action::None;
        player.Activities().Interrupt(game::ActivityChange::Reset);
        player.moving = false;
        player.lingerUntil = m_server.m_time + m_server.m_config.resumeGraceSeconds;
        MV_INFO("{} (player {}) lost connection; keeping them for {:.0f}s", player.name, player.id, m_server.m_config.resumeGraceSeconds);
        break;
    }

    case net::NetEvent::Type::Received: {
        const auto type = net::PeekType(event.data);
        const auto playerIt = m_peerToPlayer.find(event.peer);
        Player* player = playerIt == m_peerToPlayer.end() ? nullptr : &m_server.m_players.at(playerIt->second);
        if (!type) {
            if (player) m_server.m_guard.Caught(*player, anticheat::Offence::BadMessage);
            break;
        }
        if (player && *type != net::MessageType::Goodbye && !m_server.m_guard.Allow(*player, *type)) break;
        // One Hello per connection. A later one could follow a goodbye in the same batch, and would let in someone whose
        // connection is already closed: a character nobody controls that never leaves.
        if (*type == net::MessageType::Hello && !player && m_awaitingHello.contains(event.peer)) {
            net::Hello hello;
            if (net::Decode(event.data, hello)) {
                HandleHello(event.peer, hello);
            } else {
                Reject(event.peer, net::RejectReason::BadRequest, "The server couldn't understand the game.");
            }
        } else if (*type == net::MessageType::Goodbye && player) {
            const std::uint32_t id = player->id;
            ++m_server.m_metrics.logouts;
            m_peerToPlayer.erase(event.peer);
            m_server.m_net.Disconnect(event.peer);
            RemovePlayer(id, "logged out");
        } else if (player && !m_server.m_community.TryHandle(*player, *type, event.data)) {
            m_server.m_gameplay.Dispatch(*player, *type, event.data);
        }
        break;
    }
    }
}

bool WorldServer::Sessions::Compatible(std::uint32_t peer, std::uint64_t compatibility)
{
    const auto expected = m_server.Compatibility();
    if (compatibility == expected) return true;
    MV_WARN("Connection {} has data {:016x}, expected {:016x}", peer, compatibility, expected);
    Reject(peer, net::RejectReason::ContentMismatch,
        "Your world or gameplay data differs from this server. Install the matching Miravelle update, restart the game and try again.");
    return false;
}

void WorldServer::Sessions::HandleHello(std::uint32_t peer, const net::Hello& hello)
{
    m_awaitingHello.erase(peer);

    if (hello.protocolVersion != net::kProtocolVersion) {
        MV_INFO("Connection {} has protocol {} (we have {}); turning it away", peer, hello.protocolVersion, net::kProtocolVersion);
        Reject(peer, net::RejectReason::VersionMismatch,
            hello.protocolVersion < net::kProtocolVersion ? "Your game is out of date. Please update Miravelle to play on this server."
                                                          : "This server is running an older version of Miravelle than your game.");
        return;
    }

    // Check before a resume can take over a player or a ticket can be consumed.
    if (!Compatible(peer, hello.compatibility)) return;

    // Coming back after a dropped connection?
    if (hello.resumeToken != 0) {
        for (auto& [id, p] : m_server.m_players) {
            if (p.resumeToken == hello.resumeToken) {
                if (p.peer != 0) { // the old connection hasn't timed out yet; this one replaces it
                    ++m_server.m_metrics.replacements;
                    m_peerToPlayer.erase(p.peer);
                    m_server.m_net.Disconnect(p.peer);
                }
                MV_INFO("{} (player {}) reconnected", p.name, p.id);
                Admit(peer, p, true);
                return;
            }
        }
        // A resume is never a request to create a new guest or redeem a spent ticket.
        Reject(peer, net::RejectReason::LoginRequired, "Your session expired. Please join again.");
        return;
    }

    if (!hello.ticket.empty() && m_server.m_db) {
        m_awaitingTicket.insert(peer);
        auto alive = m_server.m_alive;
        m_server.m_db->Post([this, alive, peer, ticket = hello.ticket, compatibility = hello.compatibility](Database& db) -> DatabaseWorker::Reply {
            auto saved = store::RedeemTicket(db, ticket);
            const auto admission = saved ? store::ClaimCharacter(db, saved->id, &saved->session) : store::Admission::Failed;
            return [this, alive, peer, compatibility, admission, saved = std::move(saved), version = game::ContentVersion()] {
                if (*alive) ArriveWithTicket(peer, saved, admission, version, compatibility);
                else if (admission == store::Admission::Claimed) m_server.m_persistence.AbandonClaim(saved->id);
            };
        });
        return;
    }

    if (!m_server.m_config.allowGuests) {
        Reject(peer, net::RejectReason::LoginRequired, "Please log in to play.");
        return;
    }
    if (m_server.m_players.size() >= m_server.m_config.maxPlayers) {
        Reject(peer, net::RejectReason::ServerFull, "The world is full. Please try again in a little while.");
        return;
    }
    const std::uint32_t id = m_nextPlayerId++;
    Player& player = m_server.m_players[id];
    player.id = id;
    player.name = CleanName(hello.name, id);
    player.appearance = hello.appearance;
    player.resumeToken = m_random() | 1; // never 0, which means "none"
    player.state.position = m_server.m_rules.spawn;
    if (hello.spawn && m_server.m_config.allowSpawnRequests) {
        const glm::vec2 s = glm::clamp(*hello.spawn, m_server.m_world->MinBounds(), m_server.m_world->MaxBounds());
        player.state.position = glm::vec3(s.x, m_server.m_world->GroundHeight(s.x, s.y, 1000.0f, 0.0f), s.y);
    }
    MV_INFO("{} (player {}, guest) joined from {} (game v{})", player.name, id, m_server.m_net.Address(peer), hello.gameVersion);
    Admit(peer, player, false);
}

void WorldServer::Sessions::ArriveWithTicket(std::uint32_t peer, const std::optional<store::SavedCharacter>& saved, store::Admission admission,
    std::uint32_t loadedVersion, std::uint64_t compatibility)
{
    // A new claim with no admitted player needs only a release. Retry it like a save.
    const auto abandon = [&] {
        if (admission == store::Admission::Claimed) m_server.m_persistence.AbandonClaim(saved->id);
    };
    if (!m_awaitingTicket.erase(peer)) {
        abandon();
        return;
    }
    if (!saved || admission == store::Admission::Failed) {
        Reject(peer, net::RejectReason::LoginRequired, "Couldn't load your character. Sign in and retry. If this continues, contact support.");
        return;
    }
    // Definitions can change while PostgreSQL is loading the character.
    if (!Compatible(peer, compatibility)) {
        abandon();
        return;
    }
    // Already in the world (another computer, or a connection that hasn't timed out)? This one takes over.
    for (auto& [id, p] : m_server.m_players) {
        if (p.persistence.Id() == saved->id) {
            if (p.peer != 0) {
                m_server.m_net.Send(p.peer, net::Channel::Reliable, net::Encode(net::Goodbye{"You logged in somewhere else."}));
                ++m_server.m_metrics.replacements;
                m_peerToPlayer.erase(p.peer);
                m_server.m_net.Disconnect(p.peer);
            }
            p.resumeToken = m_random() | 1; // the old connection can't come back
            MV_INFO("{} (player {}) logged in again from {}", p.name, p.id, m_server.m_net.Address(peer));
            Admit(peer, p, false);
            return;
        }
    }
    // A ticket read can race a logout. Never admit a stale copy while its replacement is pending.
    if (!m_server.m_persistence.CanAdmit(saved->id, admission)) {
        abandon();
        Reject(peer, net::RejectReason::LoginRequired, "Your character is still saving. Please log in again shortly.");
        return;
    }
    if (m_server.m_players.size() >= m_server.m_config.maxPlayers) {
        abandon();
        Reject(peer, net::RejectReason::ServerFull, "The world is full. Please try again in a little while.");
        return;
    }
    // A reload may have finished after the worker started reading. Never send
    // inventory the live world cannot interpret or overwrite it on logout.
    const bool reloaded = loadedVersion != game::ContentVersion();
    if (reloaded && !store::ValidCharacterItems(*saved)) {
        abandon();
        Reject(peer, net::RejectReason::LoginRequired, "Item definitions changed while signing in. Please retry.");
        return;
    }
    const std::uint32_t id = m_nextPlayerId++;
    Player& player = m_server.m_players[id];
    player.id = id;
    player.persistence = m_server.m_persistence.StartSession(*saved, m_server.m_tickCount);
    player.name = saved->name;
    player.accountId = saved->accountId;
    player.appearance = saved->appearance.Pack();
    player.role = saved->role;
    player.character = saved->character;
    if (reloaded) {
        game::RefreshQuests(player.character.quests);
        game::UpdateObjectives(player.character);
    }
    player.resumeToken = m_random() | 1;
    player.state.position = saved->position.value_or(m_server.m_rules.spawn); // new characters start at the beginning
    player.yaw = saved->position ? saved->yaw : 0.0f;
    MV_INFO("{} (player {}, character {}) joined from {}", player.name, id, player.persistence.Id(), m_server.m_net.Address(peer));
    Admit(peer, player, false);
}

void WorldServer::Sessions::Admit(std::uint32_t peer, Player& player, bool resumed)
{
    player.peer = peer;
    player.queue.clear();
    player.lastQueued = player.lastRun;
    constexpr double kStartingTimeBudget = 0.25;
    player.timeBudget = kStartingTimeBudget;
    player.view = {}; // A new connection knows nobody yet and starts at the welcome position.
    player.action = net::Action::None;
    player.Activities().Interrupt(game::ActivityChange::Reset);
    player.moving = false;
    player.watch.Connected(m_server.m_guard.Now());
    m_peerToPlayer[peer] = player.id;

    net::Welcome welcome;
    welcome.resumed = resumed;
    welcome.playerId = player.id;
    welcome.resumeToken = player.resumeToken;
    welcome.tickRate = static_cast<std::uint16_t>(m_server.m_config.tickRate);
    welcome.worldHash = m_server.m_worldHash;
    welcome.lastSequence = player.lastRun;
    welcome.name = player.name;
    welcome.state = player.state;
    welcome.yaw = player.yaw;
    welcome.role = player.role;
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(welcome));
    // Then everything about their character, and which trees are down.
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Weather{m_server.m_time, m_server.WorldClock(), m_server.m_weather.Current()}));
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::TreeStates{m_server.m_trees.Felled()}));
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::GateStates{m_server.m_gates.OpenGates()}));
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::MarketPrices{game::CurrentMarket().Prices()}));
}

void WorldServer::Sessions::Reject(std::uint32_t peer, net::RejectReason reason, const std::string& message)
{
    m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Reject{reason, message}));
    m_server.m_net.Disconnect(peer);
}

void WorldServer::Sessions::Kick(std::uint32_t id, const std::string& message)
{
    const auto it = m_server.m_players.find(id);
    if (it == m_server.m_players.end()) return;
    if (const std::uint32_t peer = it->second.peer) {
        m_server.m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Goodbye{message}));
        m_server.m_net.Disconnect(peer);
    }
    RemovePlayer(id, "removed");
}

void WorldServer::Sessions::RemovePlayer(std::uint32_t id, const char* why)
{
    const auto it = m_server.m_players.find(id);
    if (it == m_server.m_players.end()) {
        return;
    }
    MV_INFO("{} (player {}) left the world: {}", it->second.name, id, why);
    m_server.Save(it->second, true);
    if (it->second.peer != 0) {
        m_peerToPlayer.erase(it->second.peer);
    }
    m_server.m_players.erase(it); // others are told when their interest next updates
}

std::string WorldServer::Sessions::CleanName(const std::string& requested, std::uint32_t id)
{
    // Plain letters, digits, spaces, hyphens and apostrophes; no leading, trailing or doubled spaces.
    std::string name;
    for (const char c : requested) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '\'';
        if (letter) {
            name += c;
        } else if (c == ' ' && !name.empty() && name.back() != ' ') {
            name += ' ';
        }
        if (name.size() >= net::kMaxNameLength) break;
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name.empty() ? "Traveller " + std::to_string(id) : name;
}

} // namespace mv
