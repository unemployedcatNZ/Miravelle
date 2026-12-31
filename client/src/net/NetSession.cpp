#include "net/NetSession.h"
#include "Diagnostics.h"

#include "miravelle/shared/game/Market.h"
#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

namespace mv {

NetSession::~NetSession() { Shutdown(); }

// A dropped world connection retries in the background. Gameplay stays suspended
// until the server has supplied both Welcome and the character snapshot.

void NetSession::Start(const Settings& settings)
{
    Shutdown();
    m_settings = settings;
    m_weather = {};
    m_worldClockAhead.reset();
    m_lastSend = -1.0;
    m_playerId = 0;
    m_status = Status::Connecting;
    m_nextAttempt = 0.0;
    m_everJoined = false; // a new character: nothing to carry on from
    m_resumeToken = 0;
    m_toldUnreachable = false;
    m_refusedReason.clear();
    m_remotes.clear();
}

// Says goodbye if we're in the world, so the server can save and let the character go at once rather than waiting
// for the connection to time out.
void NetSession::Shutdown()
{
    if (m_client.IsConnected() && (Joined() || m_status == Status::Synchronizing)) {
        m_client.Send(net::Channel::Reliable, net::Encode(net::Goodbye{"Logging out"}));
    }
    m_client.Disconnect();
    m_status = Status::Idle;
    m_attempting = false;
    m_pendingWelcome.reset();
    m_clock.Reset();
    m_remotes.clear();
}

void NetSession::Connect(double localTime)
{
    const auto expected = m_settings.known ? m_settings.known->Find(m_settings.host, m_settings.port) : std::nullopt;
    m_attempting = m_client.Connect(m_settings.host, m_settings.port, expected);
    if (!m_attempting) {
        MV_WARN("Couldn't start connecting to {}:{}", m_settings.host, m_settings.port);
        m_nextAttempt = localTime + kRetrySeconds;
    }
}

// The first thing sent on joining. The ticket is the one the login server gave us: it proves which account and
// character this is, so the world server never sees a password. The resume token, from the last Welcome, lets the
// server hand back the same character if we dropped out briefly. The version lets it turn away an out-of-date game.
void NetSession::SendHello(std::optional<glm::vec2> spawn)
{
    net::Hello hello;
    hello.gameVersion = std::string(kVersion);
    hello.name = m_settings.name;
    hello.resumeToken = m_resumeToken;
    hello.spawn = spawn;
    hello.appearance = m_settings.appearance;
    hello.ticket = m_settings.ticket;
    hello.compatibility = game::CompatibilityId(m_settings.worldHash);
    m_client.Send(net::Channel::Reliable, net::Encode(hello));
}

NetSession::Events NetSession::Poll(double localTime, std::optional<glm::vec2> spawn)
{
    Events events;
    if (m_status == Status::Idle || PlayingOffline() || m_status == Status::Refused) {
        return events;
    }

    if (Joined() && localTime - m_lastPoll > 1.0) {
        MV_WARN("Client game loop paused for {:.2f}s while online (ENet RTT {} ms)", localTime - m_lastPoll, PingMs());
    }
    m_lastPoll = localTime;

    // Not connected and not waiting on an attempt: try (again).
    if ((m_status == Status::Connecting || m_status == Status::Reconnecting) && !m_attempting && !m_client.IsConnected() &&
        localTime >= m_nextAttempt) {
        Connect(localTime);
    }

    m_events.clear();
    m_client.Poll(m_events);
    for (const net::NetEvent& event : m_events) {
        switch (event.type) {
        case net::NetEvent::Type::Connected:
            m_attempting = false;
            // Trust on first use: remember this server's key, so a different server at the same address is caught.
            MV_INFO("Connected to {}:{}; joining", m_settings.host, m_settings.port);
            if (m_settings.known && m_client.ServerKey()) {
                m_settings.known->Remember(m_settings.host, m_settings.port, *m_client.ServerKey());
            }
            SendHello(spawn);
            break;
        case net::NetEvent::Type::Disconnected:
            m_attempting = false;
            m_nextAttempt = localTime + kRetrySeconds;
            if (m_status == Status::Refused) {
                break;
            }
            if (m_client.KeyMismatch()) {
                MV_ERROR("{}:{} didn't prove it's the server we played on before; not joining", m_settings.host, m_settings.port);
                m_status = Status::Refused;
                m_refusedReason = "the server's identity has changed";
                events.notices.push_back("This server isn't the one you played on before (its key has changed), so the game won't trust it.");
                break;
            }
            // Dropped while playing: forget everyone we could see (they'll be sent again) and try again shortly.
            if (Joined() || m_status == Status::Synchronizing) {
                m_pendingWelcome.reset();
                Diagnostics::Client().Record(Diagnostics::Event::LostConnection);
                MV_WARN("Lost connection to the server");
                events.notices.push_back("Lost connection to the server. Reconnecting...");
                events.lostConnection = true;
                m_status = Status::Reconnecting;
                m_remotes.clear();
                m_clock.Reset();
                m_nextAttempt = localTime + 1.0;
            } else if (!m_toldUnreachable) { // couldn't connect at all: say so once, then keep trying quietly
                m_toldUnreachable = true;
                Diagnostics::Client().Record(Diagnostics::Event::Unreachable);
                MV_INFO("No answer from {}:{}; will keep trying", m_settings.host, m_settings.port);
                events.notices.push_back("Can't reach the world server. Trying again...");
            }
            break;
        case net::NetEvent::Type::Received:
            if (m_status != Status::Refused) HandleMessage(event.data, localTime, events);
            break;
        }
    }
    return events;
}

// Decodes one message from the server and adds what it means to `events` for the game to act on. Messages are only
// decoded, never trusted to be well formed: one that won't decode is dropped.
void NetSession::HandleMessage(const std::vector<std::uint8_t>& data, double localTime, Events& events)
{
    const auto type = net::PeekType(data);
    if (!type) {
        return;
    }
    switch (*type) {
    case net::MessageType::Welcome: {
        net::Welcome welcome;
        if (!net::Decode(data, welcome)) break;
        if (m_resumeToken != 0 && !welcome.resumed) {
            m_status = Status::Refused;
            m_refusedReason = "Your session expired. Please join again.";
            m_client.Send(net::Channel::Reliable, net::Encode(net::Goodbye{"Session expired"}));
            m_client.Disconnect();
            break;
        }
        m_status = Status::Synchronizing;
        m_playerId = welcome.playerId;
        m_resumeToken = welcome.resumeToken;
        m_tickSeconds = 1.0 / std::max<int>(1, welcome.tickRate);
        m_remotes.clear();
        Diagnostics::Client().Record(Diagnostics::Event::Joined);
        MV_INFO("Joined the world as {} (player {}){}", welcome.name, welcome.playerId, welcome.resumed ? ", carrying on where we were" : "");
        m_pendingWelcome = std::move(welcome);
        break;
    }
    case net::MessageType::Reject: {
        net::Reject reject;
        if (!net::Decode(data, reject)) break;
        Diagnostics::Client().Record(Diagnostics::Event::Refused);
        MV_WARN("The server turned us away: {}", reject.message);
        m_status = Status::Refused;
        m_refusedReason = reject.message;
        events.notices.push_back(reject.message);
        m_client.Disconnect();
        break;
    }
    case net::MessageType::PlayerState: {
        // Where the server has our own character; several can arrive in one poll, and only the newest matters (it's
        // used to correct our prediction; see Predictor::Reconcile).
        net::PlayerState state;
        if (net::Decode(data, state) && (!events.playerState || state.lastSequence >= events.playerState->lastSequence)) {
            events.playerState = state;
        }
        break;
    }
    case net::MessageType::Snapshot: {
        // Everyone else's positions as of a server tick. They're buffered rather than shown at once: other players are
        // drawn a little in the past (kInterpolationDelay), smoothly between two snapshots, so they move evenly even when
        // packets arrive unevenly. The tick also keeps our estimate of the server's clock up to date.
        net::Snapshot snapshot;
        if (!net::Decode(data, snapshot)) break;
        const double serverTime = snapshot.serverTick * m_tickSeconds;
        m_clock.Observe(serverTime, localTime);
        for (const net::EntityState& e : snapshot.entities) {
            if (const auto it = m_remotes.find(e.id); it != m_remotes.end()) {
                it->second.snapshots.Push(serverTime, e);
            }
        }
        break;
    }
    case net::MessageType::EntityEnter: {
        // Someone has come into view (never ourselves; we're simulated locally).
        net::EntityEnter enter;
        if (!net::Decode(data, enter) || enter.state.id == m_playerId) break;
        Remote& remote = m_remotes[enter.state.id];
        remote.name = enter.name;
        remote.appearance = enter.appearance;
        remote.role = enter.role;
        remote.snapshots = {};
        // Place them now; snapshots take over from here.
        remote.snapshots.Push(m_clock.Synced() ? m_clock.Now(localTime) - net::kInterpolationDelay - m_tickSeconds : 0.0, enter.state);
        break;
    }
    case net::MessageType::EntityLeave: {
        net::EntityLeave leave;
        if (net::Decode(data, leave)) {
            m_remotes.erase(leave.id);
        }
        break;
    }
    case net::MessageType::Goodbye: {
        net::Goodbye bye;
        if (net::Decode(data, bye)) {
            MV_WARN("The server said goodbye: {}", bye.reason);
            m_status = Status::Refused;
            m_refusedReason = bye.reason;
            m_client.Disconnect();
        }
        break;
    }
    case net::MessageType::Progress: {
        net::Progress progress;
        if (net::Decode(data, progress)) {
            if (m_status == Status::Synchronizing && m_pendingWelcome) {
                events.notices.push_back(m_everJoined ? "Reconnected." : "Connected to the world server.");
                events.welcome = std::move(m_pendingWelcome);
                m_pendingWelcome.reset();
                m_status = Status::Joined;
                m_everJoined = true;
            }
            if (Joined()) events.progress = std::move(progress.character);
        } else {
            Diagnostics::Client().Record(Diagnostics::Event::InvalidCharacter);
            MV_WARN("Couldn't read our character from the server");
            if (m_status == Status::Synchronizing) {
                Shutdown();
                m_status = Status::Refused;
                m_refusedReason = "Couldn't load your character. Please try again.";
            }
        }
        break;
    }
    case net::MessageType::GameEvents: {
        net::GameEvents game;
        if (net::Decode(data, game)) {
            events.gameEvents.insert(events.gameEvents.end(), game.events.begin(), game.events.end());
        }
        break;
    }
    case net::MessageType::TreeStates: {
        net::TreeStates trees;
        if (net::Decode(data, trees)) {
            events.felledTrees = std::move(trees.felled);
        }
        break;
    }
    case net::MessageType::LootContents: {
        net::LootContents loot;
        if (net::Decode(data, loot)) events.loot.push_back(std::move(loot));
        break;
    }
    case net::MessageType::GroundState: {
        net::GroundState ground;
        if (net::Decode(data, ground)) events.ground = std::move(ground.items);
        break;
    }
    case net::MessageType::Weather: {
        net::Weather update;
        if (net::Decode(data, update)) {
            m_clock.Observe(update.serverTime, localTime);
            m_weather = update.forecast;
            m_worldClockAhead = update.worldClock - update.serverTime;
        }
        break;
    }
    case net::MessageType::MarketPrices: {
        net::MarketPrices prices;
        if (net::Decode(data, prices)) game::CurrentMarket().SetPrices(std::move(prices.prices)); // shown in tooltips from now on
        break;
    }
    case net::MessageType::GateStates: {
        net::GateStates gates;
        if (net::Decode(data, gates)) {
            events.openGates = std::move(gates.open);
        }
        break;
    }
    case net::MessageType::ChatLine: {
        net::ChatLine line;
        if (net::Decode(data, line)) events.chat.push_back(std::move(line));
        break;
    }
    case net::MessageType::Creatures: {
        net::Creatures creatures;
        if (net::Decode(data, creatures)) {
            events.creatures = std::move(creatures);
        }
        break;
    }
    case net::MessageType::ReportList: {
        net::ReportList m;
        if (net::Decode(data, m)) events.reports = std::move(m);
        break;
    }
    case net::MessageType::OpenedReports:
    case net::MessageType::SubmitReport:
    case net::MessageType::RequestReports:
    case net::MessageType::UpdateReport:
    case net::MessageType::Attack:
    case net::MessageType::StopAttack:
    case net::MessageType::ChatSay:
    case net::MessageType::AbandonQuest:
    case net::MessageType::UseGate:
    case net::MessageType::Hello:
    case net::MessageType::Input:
    case net::MessageType::FinishTalk:
    case net::MessageType::StartChop:
    case net::MessageType::StopChop:
    case net::MessageType::DevSetup:
        break; // only servers receive these: listed so the compiler warns when a new message type isn't handled
    }
}

// Requests to the server. Each is only sent once we've joined: offline, the game applies the same rules itself.
// They ask; the server decides, and its answer comes back as state or game events.

void NetSession::OpenedReports()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::OpenedReports{}));
}

void NetSession::SubmitReport(const net::SubmitReport& report)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(report));
}

void NetSession::RequestReports()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::RequestReports{}));
}

void NetSession::UpdateReport(const net::UpdateReport& update)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(update));
}

void NetSession::AbandonQuest(const std::string& quest)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::AbandonQuest{quest}));
}

void NetSession::Say(const std::string& text)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::ChatSay{text}));
}

void NetSession::FinishTalk(const std::string& npc)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::FinishTalk{npc}));
}

void NetSession::StartChop(std::uint32_t tree)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StartChop{tree}));
}

void NetSession::UseGate(std::uint8_t gate, bool open)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::UseGate{gate, open}));
}

void NetSession::Attack(std::uint32_t creature)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::Attack{creature}));
}

void NetSession::CastSpell(std::uint8_t spell, std::uint32_t target)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::CastSpell{spell, target}));
}

void NetSession::StopAttack()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StopAttack{}));
}

void NetSession::StartSmelt()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StartSmelt{}));
}

void NetSession::StopSmelt()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StopSmelt{}));
}

void NetSession::StartFish()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StartFish{}));
}

void NetSession::StopFish()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StopFish{}));
}

void NetSession::StartCook()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StartCook{}));
}

void NetSession::StopCook()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StopCook{}));
}

void NetSession::Examine(const std::string& id)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::ExamineThing{id}));
}

void NetSession::StopChop()
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::StopChop{}));
}

void NetSession::SendDevSetup(const game::DevSetup& setup)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::DevSetupMessage{setup}));
}

// Movement goes on the unreliable channel, no more often than kSendInterval. Each send repeats every command the server
// hasn't confirmed yet (up to kMaxCommandsPerInput), so a lost packet costs nothing: the next one carries the same
// commands again, and the server skips any it has already run.
void NetSession::SendMovement(double localTime, const std::deque<net::MoveCommand>& pending)
{
    if (m_status != Status::Joined || pending.empty() || localTime - m_lastSend < kSendInterval) {
        return;
    }
    m_lastSend = localTime;
    net::Input input;
    const std::size_t first = pending.size() > net::kMaxCommandsPerInput ? pending.size() - net::kMaxCommandsPerInput : 0;
    input.commands.assign(pending.begin() + static_cast<std::ptrdiff_t>(first), pending.end());
    m_client.Send(net::Channel::Unreliable, net::Encode(input));
    m_client.Flush();
}

} // namespace mv

namespace mv {

// Item requests name bag slots; out-of-range slots aren't even sent (the server checks again anyway).
void NetSession::Equip(int bagSlot)
{
    if (Joined() && bagSlot >= 0 && bagSlot < Inventory::kSlots) {
        m_client.Send(net::Channel::Reliable, net::Encode(net::EquipItem{static_cast<std::uint8_t>(bagSlot)}));
    }
}

void NetSession::Drop(int bagSlot)
{
    if (Joined() && bagSlot >= 0 && bagSlot < Inventory::kSlots) {
        m_client.Send(net::Channel::Reliable, net::Encode(net::DropItem{static_cast<std::uint8_t>(bagSlot)}));
    }
}

void NetSession::Eat(int bagSlot)
{
    if (Joined() && bagSlot >= 0 && bagSlot < Inventory::kSlots) {
        m_client.Send(net::Channel::Reliable, net::Encode(net::EatItem{static_cast<std::uint8_t>(bagSlot)}));
    }
}

void NetSession::OpenLoot(std::uint32_t creature)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::OpenLoot{creature}));
}

void NetSession::TakeLoot(std::uint32_t creature, int index)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::TakeLoot{creature, static_cast<std::int16_t>(index)}));
}

void NetSession::PickUp(std::uint32_t id)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::PickUpItem{id}));
}

void NetSession::Unequip(EquipSlot slot)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::UnequipItem{slot}));
}

void NetSession::TakeTool(ToolKind kind)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::TakeTool{kind}));
}

void NetSession::BankDeposit(int bagSlot, int count, int tab)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::BankDeposit{static_cast<std::uint8_t>(bagSlot), count, static_cast<std::uint8_t>(tab)}));
}

void NetSession::BankDepositAll(int tab)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::BankDepositAll{static_cast<std::uint8_t>(tab)}));
}

void NetSession::BankWithdraw(int slot, int count)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::BankWithdraw{static_cast<std::uint16_t>(slot), count}));
}

void NetSession::BankMove(int from, int to)
{
    if (Joined()) m_client.Send(net::Channel::Reliable, net::Encode(net::BankMove{static_cast<std::uint16_t>(from), static_cast<std::uint16_t>(to)}));
}

} // namespace mv
