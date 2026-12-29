#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/game/Market.h"
#include "miravelle/shared/Version.h"
#include "miravelle/shared/net/Interest.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace mv {

namespace {

// Lets a client run a little ahead of the server's clock (network jitter) but not bank time to speed up later.
constexpr double kMaxTimeBudget = 0.5;
constexpr double kStartingTimeBudget = 0.25;
// More queued than this (seconds of movement) means the client is far ahead or misbehaving: drop the backlog.
constexpr double kMaxQueuedSeconds = 2.0;

} // namespace

WorldServer::WorldServer(const ServerConfig& config, std::unique_ptr<CollisionWorld> world, const net::WorldRules& rules,
    std::vector<game::TreeInfo> trees, const std::vector<game::CreatureSpawn>& spawns)
    : m_config(config)
    , m_autosaves(config.autosaveSeconds, config.tickRate)
    , m_world(std::move(world))
    , m_rules(rules)
    , m_random(std::random_device{}())
    , m_gameRandom(std::random_device{}())
    , m_trees(std::move(trees))
{
    m_worldHash = m_trees.WorldHash(m_world->ShapesHash());
    m_gates = game::Gates(*m_world, game::TutorialGates()); // after the fingerprint: gates are built in code on both sides
    m_creatures.Populate(spawns, m_gameRandom);
    if (!m_config.databaseConnection.empty()) {
        m_db = std::make_unique<DatabaseWorker>(m_config.databaseConnection);
        // The market as it was left: until this arrives, everything is at its base value.
        m_db->Post([this, alive = m_alive](Database& db) -> DatabaseWorker::Reply {
            auto prices = store::LoadPrices(db);
            return [this, alive, prices = std::move(prices)]() mutable {
                if (!*alive) return;
                if (!prices) {
                    MV_ERROR("Couldn't read the market prices; everything is at its base value");
                    return;
                }
                MV_INFO("Market: {} items priced", prices->size());
                game::CurrentMarket().SetPrices(std::move(*prices));
                BroadcastPrices();
            };
        });
    }
}

void WorldServer::SetPrice(const std::string& item, int price)
{
    if (!FindItem(item)) return;
    if (price < 0) game::CurrentMarket().ClearPrice(item);
    else game::CurrentMarket().SetPrice(item, price);
    if (m_db) {
        m_db->Post([item, price](Database& db) -> DatabaseWorker::Reply {
            const bool ok = price < 0 ? store::ClearPrice(db, item) : store::SavePrice(db, item, price);
            if (!ok) MV_ERROR("Couldn't save the price of {}", item);
            return {};
        });
    }
    BroadcastPrices();
}

void WorldServer::BroadcastPrices()
{
    const std::vector<std::uint8_t> message = net::Encode(net::MarketPrices{game::CurrentMarket().Prices()});
    for (const auto& [peer, id] : m_peerToPlayer) m_net.Send(peer, net::Channel::Reliable, message);
}

WorldServer::~WorldServer()
{
    Shutdown();
}

WorldServer::ShutdownResult WorldServer::Shutdown()
{
    if (m_shutdown) return *m_shutdown;
    Stop();
    *m_alive = false; // late ticket replies release claims instead of admitting players
    const auto start = Clock::now();
    MV_INFO("world_shutdown state=stopping players={} connected={} pending_saves={}", PlayerCount(), ConnectedCount(), PendingSaves());
    const auto bye = net::Encode(net::Goodbye{"The server is shutting down."});
    for (const auto& [peer, id] : m_peerToPlayer) {
        m_net.Send(peer, net::Channel::Reliable, bye);
        m_net.Disconnect(peer);
    }
    for (const auto peer : m_awaitingTicket) Reject(peer, net::RejectReason::ServerFull, "The world is shutting down.");
    for (const auto& [peer, since] : m_awaitingHello) Reject(peer, net::RejectReason::ServerFull, "The world is shutting down.");
    m_net.Flush();

    // Include disconnected characters still in grace. Journal every final snapshot
    // before starting the retry budget, even if PostgreSQL is already unavailable.
    for (auto& [id, player] : m_players) Save(player, true);
    for (auto& [id, entry] : m_saves) entry.retryAt = m_time;
    const auto drainStart = Clock::now();
    const auto deadline = drainStart + std::chrono::seconds(10);
    auto nextReport = drainStart;
    const double stoppedAt = m_time;
    ShutdownResult result;
    while (m_db) {
        const auto now = Clock::now();
        m_time = stoppedAt + std::chrono::duration<double>(now - drainStart).count();
        SubmitSaves();
        if (now >= nextReport) {
            MV_INFO("world_shutdown state=draining pending_saves={} db_jobs={}", PendingSaves(), m_db->Pending());
            nextReport = now + std::chrono::seconds(1);
        }

        // Service reliable disconnects without running simulation or accepting new logins.
        m_events.clear();
        m_net.Poll(m_events);
        for (const auto& event : m_events) {
            if (event.type == net::NetEvent::Type::Connected) Reject(event.peer, net::RejectReason::ServerFull, "The world is shutting down.");
        }
        m_net.Flush();
        m_db->Drain(0.05);
        result.jobs = m_db->Pending();
        // A job can finish between Drain's reply poll and Pending. Once idle
        // the worker cannot create another reply until this thread posts work.
        if (!result.jobs) m_db->Poll();
        result.pending = PendingSaves();
        if (result.Clean() || Clock::now() >= deadline) break;
        if (!result.jobs) std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    if (result.Clean()) {
        MV_INFO("world_shutdown state=clean pending_saves=0 db_jobs=0 elapsed_ms={}", elapsed);
    } else {
        std::size_t unconfirmed = 0, journaled = 0;
        for (const auto& [id, entry] : m_saves) {
            if (!entry.latest) {
                MV_ERROR("Unconfirmed session release for character {}", id);
                continue;
            }
            ++unconfirmed;
            if (entry.durable) ++journaled;
            MV_ERROR("Unconfirmed save for character {} sequence={} journaled={}", id, entry.latest->sequence, entry.durable);
        }
        MV_ERROR("world_shutdown state=timeout pending_saves={} unconfirmed={} journaled={} db_jobs={} elapsed_ms={}",
            result.pending, unconfirmed, journaled, result.jobs, elapsed);
    }
    m_shutdown = result;
    return result;
}

bool WorldServer::Start()
{
    if (m_shutdown) return false;
    if (!m_net.Listen(m_config.port, m_config.maxPlayers + 16, m_config.identity, m_config.loopbackOnly)) {
        MV_ERROR("Couldn't open port {} (is another server already running?)", m_config.port);
        return false;
    }
    if (m_db) {
        auto ready = std::make_shared<bool>(false);
        m_db->Post([this, ready](Database& db) -> DatabaseWorker::Reply {
            const bool ok = m_journal.BeginWorld(db, m_config.journalRoot);
            return [ready, ok] { *ready = ok; };
        });
        m_db->Drain(120);
        if (!*ready) {
            MV_ERROR("Could not claim the world database. Check migrations and other running world servers.");
            return false;
        }
    }
    MV_INFO("Listening on UDP port {} (protocol {}, world {} shapes, hash {:016x})", m_config.port, net::kProtocolVersion,
        m_world->ShapeCount(), m_worldHash);
    return true;
}

WorldServer::Activity WorldServer::MeasureActivity() const
{
    Activity stats{m_net.BytesSent(), m_net.BytesReceived()};
    stats.autosaves = m_autosavesThisTick;
    stats.dbJobs = m_dbJobs;
    for (const auto& [id, player] : m_players) {
        if (!player.peer) continue;
        stats.visiblePairs += player.known.size();
        if (EntityOf(player).speed > 0.1f) ++stats.moving;
        if (player.fighter.swinging) ++stats.fighting;
        if (player.chop.tree >= 0) ++stats.gathering;
    }
    return stats;
}

void WorldServer::RecordMetrics(Clock::time_point now, double tickMs)
{
    const double budgetMs = 1000.0 / m_config.tickRate;
    m_dbJobs = m_db ? m_db->Pending() : 0;
    double oldest = 0;
    for (const auto& [id, save] : m_saves) {
        oldest = std::max(oldest, std::chrono::duration<double>(now - save.since).count());
    }
    auto& w = m_metrics;
    w.Record(tickMs, budgetMs, m_dbJobs, oldest);
    const double seconds = std::chrono::duration<double>(now - m_windowStart).count();
    if (seconds < 5.0) return;

    std::vector<std::uint32_t> rtt;
    rtt.reserve(ConnectedCount());
    for (const auto& [peer, id] : m_peerToPlayer) rtt.push_back(m_net.RoundTripMs(peer));
    std::sort(rtt.begin(), rtt.end());
    const auto percentile = [&](std::size_t p) {
        return rtt.empty() ? 0u : rtt[(rtt.size() * p - 1) / 100];
    };
    const auto alerts = w.Alerts(budgetMs, percentile(95));
    const bool warning = alerts != "none";
    spdlog::log(warning ? spdlog::level::warn : spdlog::level::info,
        "world_metrics alerts={} window_s={:.2f} players={} disconnects={} logouts={} replacements={} "
        "rtt_p50_ms={} rtt_p95_ms={} ticks={} hz={:.2f} tick_avg_ms={:.2f} tick_max_ms={:.2f} overruns={} "
        "db_jobs={} db_peak={} pending_saves={} oldest_s={:.2f} oldest_peak_s={:.2f} "
        "save_failures={} save_retries={} retries_per_s={:.2f}",
        alerts, seconds, ConnectedCount(), w.disconnects, w.logouts, w.replacements,
        percentile(50), percentile(95), w.ticks, w.ticks / seconds, w.totalMs / w.ticks, w.maxMs, w.overruns,
        m_dbJobs, w.dbPeak, PendingSaves(), oldest, w.oldestPeak, w.failed, w.retries, w.retries / seconds);
    if (!warning && m_previousAlerts != "none") MV_INFO("world_recovered previous_alerts={}", m_previousAlerts);
    m_previousAlerts = alerts;
    w = {};
    m_windowStart = now;
}

void WorldServer::Run(const std::function<void(double)>& observe)
{
    if (m_shutdown) return;
    const auto tickInterval = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / m_config.tickRate));

    m_running.store(true);
    MV_INFO("World server running at {} ticks/second. Press Ctrl+C to stop.", m_config.tickRate);

    auto nextTick = m_windowStart = Clock::now();
    while (m_running.load()) {
        const auto start = Clock::now();
        Tick();
        const auto end = Clock::now();
        const double tickMs = std::chrono::duration<double, std::milli>(end - start).count();
        RecordMetrics(end, tickMs);
        if (observe) observe(tickMs);

        nextTick += tickInterval;
        const auto now = Clock::now();
        if (nextTick < now) {
            // We fell behind (e.g. paused in a debugger); don't try to "catch up" in a burst.
            nextTick = now;
        }
        // Acknowledge packets as they arrive instead of making them wait up to a full tick.
        // The simulation and all game event handling remain on their original fixed schedule.
        auto remaining = nextTick - now;
        while (remaining > Clock::duration::zero() && m_running.load()) {
            const auto wait = std::chrono::ceil<std::chrono::milliseconds>(remaining);
            m_net.Poll(m_events, static_cast<std::uint32_t>(wait.count()));
            remaining = nextTick - Clock::now();
        }
    }

    MV_INFO("World simulation stopped after {} ticks", m_tickCount);
}

void WorldServer::ReloadContentIfChanged()
{
    if (m_config.watchContent.empty() || m_time - m_lastContentCheck < 1.0) return;
    m_lastContentCheck = m_time;
    if (!m_contentWatcher) {
        m_contentWatcher = std::make_unique<game::ContentWatcher>(m_config.watchContent);
        MV_INFO("Watching {} for quest changes", m_config.watchContent);
        return;
    }
    if (!m_contentWatcher->Changed()) return;
    std::vector<std::string> errors;
    if (!game::LoadContent(m_config.watchContent, errors)) {
        MV_WARN("Quest files changed but have problems, so the old ones stay in use:");
        for (const std::string& e : errors) MV_WARN("  {}", e);
        return;
    }
    MV_INFO("Reloaded quests ({} quests, {} NPCs with lines)", game::GetContent().quests.size(), game::GetContent().npcs.size());
    for (auto& [id, player] : m_players) {
        game::RefreshQuests(player.character.quests);
        game::UpdateObjectives(player.character);
        if (player.peer != 0) m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    }
}

void WorldServer::Tick()
{
    if (m_shutdown) return;
    m_profile = {};
    const auto start = m_config.profileTicks ? Clock::now() : Clock::time_point{};
    const double tickSeconds = 1.0 / m_config.tickRate;
    ++m_tickCount;
    m_autosavesThisTick = 0;
    m_time += tickSeconds;
    if (m_weather.Advance(m_time)) BroadcastWeather();

    // Run may already have collected packets between ticks. Tests can drive Tick directly.
    m_net.Poll(m_events);
    for (const net::NetEvent& event : m_events) {
        HandleEvent(event);
    }
    m_events.clear();

    // Connections that never introduced themselves.
    for (auto it = m_awaitingHello.begin(); it != m_awaitingHello.end();) {
        if (m_time - it->second > m_config.helloTimeoutSeconds) {
            MV_INFO("Connection {} said nothing; closing it", it->first);
            m_net.Disconnect(it->first);
            it = m_awaitingHello.erase(it);
        } else {
            ++it;
        }
    }

    // Characters whose players didn't come back in time.
    std::vector<std::uint32_t> expired;
    for (auto& [id, player] : m_players) {
        if (player.peer == 0 && m_time > player.lingerUntil) {
            expired.push_back(id);
        }
    }
    for (const std::uint32_t id : expired) {
        RemovePlayer(id, "didn't reconnect in time");
    }

    for (auto& [id, player] : m_players) {
        if (player.peer != 0) {
            player.timeBudget = std::min(player.timeBudget + tickSeconds, kMaxTimeBudget);
            RunCommands(player);
        }
    }
    UpdateGameplay(tickSeconds);

    if (m_db) {
        m_db->Poll();
        for (auto& [id, player] : m_players) {
            if (!player.characterId || m_tickCount < player.nextAutosave) continue;
            Save(player);
            ++m_autosavesThisTick;
            player.nextAutosave += m_autosaves.Period();
        }
        SubmitSaves();
    }

    ReloadContentIfChanged();
    if (m_config.profileTicks) m_profile.simulation = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    SendUpdates();

    // Heartbeat every minute so we can see the server is alive.
    if (m_tickCount % (static_cast<std::uint64_t>(m_config.tickRate) * 60) == 0) {
        MV_INFO("Heartbeat: uptime {}s, {} connected, {} characters in the world", m_tickCount / static_cast<std::uint64_t>(m_config.tickRate),
            ConnectedCount(), PlayerCount());
    }
}

void WorldServer::HandleEvent(const net::NetEvent& event)
{
    switch (event.type) {
    case net::NetEvent::Type::Connected:
        MV_INFO("Connection {} from {}", event.peer, m_net.Address(event.peer));
        m_awaitingHello[event.peer] = m_time;
        break;

    case net::NetEvent::Type::Disconnected: {
        m_awaitingHello.erase(event.peer);
        m_awaitingTicket.erase(event.peer);
        const auto it = m_peerToPlayer.find(event.peer);
        if (it == m_peerToPlayer.end()) {
            break;
        }
        Player& player = m_players.at(it->second);
        ++m_metrics.disconnects;
        m_peerToPlayer.erase(it);
        // Keep the character for a while: if the player reconnects, they carry on where they were.
        player.peer = 0;
        player.queue.clear();
        player.action = net::Action::None;
        player.Activities().Interrupt(game::ActivityChange::Reset);
        player.moving = false;
        player.lingerUntil = m_time + m_config.resumeGraceSeconds;
        MV_INFO("{} (player {}) lost connection; keeping them for {:.0f}s", player.name, player.id, m_config.resumeGraceSeconds);
        break;
    }

    case net::NetEvent::Type::Received: {
        const auto type = net::PeekType(event.data);
        const auto playerIt = m_peerToPlayer.find(event.peer);
        Player* player = playerIt == m_peerToPlayer.end() ? nullptr : &m_players.at(playerIt->second);
        if (!type) {
            break;
        }
        if (*type == net::MessageType::Hello && !player && !m_awaitingTicket.contains(event.peer)) {
            net::Hello hello;
            if (net::Decode(event.data, hello)) {
                HandleHello(event.peer, hello);
            } else {
                Reject(event.peer, net::RejectReason::BadRequest, "The server couldn't understand the game.");
            }
        } else if (*type == net::MessageType::Input && player) {
            net::Input input;
            if (net::Decode(event.data, input)) {
                HandleInput(*player, input);
            }
        } else if (player && (*type == net::MessageType::FinishTalk || *type == net::MessageType::StartChop ||
                                 *type == net::MessageType::StopChop || *type == net::MessageType::DevSetup ||
                                 *type == net::MessageType::EquipItem || *type == net::MessageType::UnequipItem || *type == net::MessageType::TakeTool ||
                                 *type == net::MessageType::BankDeposit || *type == net::MessageType::BankDepositAll ||
                                 *type == net::MessageType::BankWithdraw || *type == net::MessageType::BankMove ||
                                 *type == net::MessageType::DropItem || *type == net::MessageType::PickUpItem ||
                                 *type == net::MessageType::StartSmelt || *type == net::MessageType::StopSmelt || *type == net::MessageType::EatItem ||
                                 *type == net::MessageType::OpenLoot || *type == net::MessageType::TakeLoot ||
                                 *type == net::MessageType::StartFish || *type == net::MessageType::StopFish ||
                                 *type == net::MessageType::StartCook || *type == net::MessageType::StopCook ||
                                 *type == net::MessageType::ExamineThing ||
                                 *type == net::MessageType::UseGate || *type == net::MessageType::Attack ||
                                 *type == net::MessageType::StopAttack || *type == net::MessageType::ChatSay ||
                                 *type == net::MessageType::AbandonQuest || *type == net::MessageType::CastSpell)) {
            HandleGameplay(*player, *type, event.data);
        } else if (player && (*type == net::MessageType::OpenedReports || *type == net::MessageType::SubmitReport ||
                                 *type == net::MessageType::RequestReports || *type == net::MessageType::UpdateReport)) {
            HandleReports(*player, *type, event.data);
        } else if (*type == net::MessageType::Goodbye && player) {
            const std::uint32_t id = player->id;
            ++m_metrics.logouts;
            m_peerToPlayer.erase(event.peer);
            m_net.Disconnect(event.peer);
            RemovePlayer(id, "logged out");
        }
        // Anything else is ignored: a well-behaved client never sends it.
        break;
    }
    }
}

bool WorldServer::Compatible(std::uint32_t peer, std::uint64_t compatibility)
{
    const auto expected = Compatibility();
    if (compatibility == expected) return true;
    MV_WARN("Connection {} has data {:016x}, expected {:016x}", peer, compatibility, expected);
    Reject(peer, net::RejectReason::ContentMismatch,
        "Your world or gameplay data differs from this server. Install the matching Miravelle update, restart the game and try again.");
    return false;
}

void WorldServer::HandleHello(std::uint32_t peer, const net::Hello& hello)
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
        for (auto& [id, p] : m_players) {
            if (p.resumeToken == hello.resumeToken) {
                if (p.peer != 0) { // the old connection hasn't timed out yet; this one replaces it
                    ++m_metrics.replacements;
                    m_peerToPlayer.erase(p.peer);
                    m_net.Disconnect(p.peer);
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

    if (!hello.ticket.empty() && m_db) {
        m_awaitingTicket.insert(peer);
        auto alive = m_alive;
        m_db->Post([this, alive, peer, ticket = hello.ticket, compatibility = hello.compatibility](Database& db) -> DatabaseWorker::Reply {
            auto saved = store::RedeemTicket(db, ticket);
            const auto admission = saved ? store::ClaimCharacter(db, saved->id, &saved->session) : store::Admission::Failed;
            return [this, alive, peer, compatibility, admission, saved = std::move(saved), version = game::ContentVersion()] {
                if (*alive) ArriveWithTicket(peer, saved, admission, version, compatibility);
                else if (admission == store::Admission::Claimed) m_saves.try_emplace(saved->id);
            };
        });
        return;
    }

    if (!m_config.allowGuests) {
        Reject(peer, net::RejectReason::LoginRequired, "Please log in to play.");
        return;
    }
    if (m_players.size() >= m_config.maxPlayers) {
        Reject(peer, net::RejectReason::ServerFull, "The world is full. Please try again in a little while.");
        return;
    }
    const std::uint32_t id = m_nextPlayerId++;
    Player& player = m_players[id];
    player.id = id;
    player.name = CleanName(hello.name, id);
    player.appearance = hello.appearance;
    player.resumeToken = m_random() | 1; // never 0, which means "none"
    player.state.position = m_rules.spawn;
    if (hello.spawn && m_config.allowSpawnRequests) {
        const glm::vec2 s = glm::clamp(*hello.spawn, m_world->MinBounds(), m_world->MaxBounds());
        player.state.position = glm::vec3(s.x, m_world->GroundHeight(s.x, s.y, 1000.0f, 0.0f), s.y);
    }
    MV_INFO("{} (player {}, guest) joined from {} (game v{})", player.name, id, m_net.Address(peer), hello.gameVersion);
    Admit(peer, player, false);
}

void WorldServer::ArriveWithTicket(std::uint32_t peer, const std::optional<store::SavedCharacter>& saved, store::Admission admission,
    std::uint32_t loadedVersion, std::uint64_t compatibility)
{
    // A new claim with no admitted player needs only a release. Retry it like a save.
    const auto abandon = [&] {
        if (admission == store::Admission::Claimed) m_saves.try_emplace(saved->id);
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
    for (auto& [id, p] : m_players) {
        if (p.characterId == saved->id) {
            if (p.peer != 0) {
                m_net.Send(p.peer, net::Channel::Reliable, net::Encode(net::Goodbye{"You logged in somewhere else."}));
                ++m_metrics.replacements;
                m_peerToPlayer.erase(p.peer);
                m_net.Disconnect(p.peer);
            }
            p.resumeToken = m_random() | 1; // the old connection can't come back
            MV_INFO("{} (player {}) logged in again from {}", p.name, p.id, m_net.Address(peer));
            Admit(peer, p, false);
            return;
        }
    }
    // A ticket read can race a logout. Never admit a stale copy while its replacement is pending.
    if (admission != store::Admission::Claimed || m_saves.contains(saved->id)) {
        abandon();
        Reject(peer, net::RejectReason::LoginRequired, "Your character is still saving. Please log in again shortly.");
        return;
    }
    if (m_players.size() >= m_config.maxPlayers) {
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
    Player& player = m_players[id];
    player.id = id;
    player.characterId = saved->id;
    player.session = saved->session;
    player.name = saved->name;
    player.appearance = saved->appearance.Pack();
    player.role = saved->role;
    player.character = saved->character;
    if (reloaded) {
        game::RefreshQuests(player.character.quests);
        game::UpdateObjectives(player.character);
    }
    player.resumeToken = m_random() | 1;
    player.state.position = saved->position.value_or(m_rules.spawn); // new characters start at the beginning
    player.yaw = saved->position ? saved->yaw : 0.0f;
    player.nextAutosave = m_autosaves.Reserve(m_tickCount);
    MV_INFO("{} (player {}, character {}) joined from {}", player.name, id, player.characterId, m_net.Address(peer));
    Admit(peer, player, false);
}

void WorldServer::Admit(std::uint32_t peer, Player& player, bool resumed)
{
    player.peer = peer;
    player.queue.clear();
    player.lastQueued = player.lastRun;
    player.timeBudget = kStartingTimeBudget;
    player.respawned = false;
    player.action = net::Action::None;
    player.Activities().Interrupt(game::ActivityChange::Reset);
    player.moving = false;
    player.known.clear(); // a new connection knows nobody yet
    m_peerToPlayer[peer] = player.id;

    net::Welcome welcome;
    welcome.resumed = resumed;
    welcome.playerId = player.id;
    welcome.resumeToken = player.resumeToken;
    welcome.tickRate = static_cast<std::uint16_t>(m_config.tickRate);
    welcome.worldHash = m_worldHash;
    welcome.lastSequence = player.lastRun;
    welcome.name = player.name;
    welcome.state = player.state;
    welcome.yaw = player.yaw;
    welcome.role = player.role;
    m_net.Send(peer, net::Channel::Reliable, net::Encode(welcome));
    // Then everything about their character, and which trees are down.
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Weather{m_time, m_weather.Current()}));
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::TreeStates{m_trees.Felled()}));
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::GateStates{m_gates.OpenGates()}));
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::MarketPrices{game::CurrentMarket().Prices()}));
}

void WorldServer::Save(Player& player, bool leaving)
{
    if (!m_db || player.characterId == 0) {
        return;
    }
    store::SavedCharacter saved;
    saved.id = player.characterId;
    saved.session = player.session;
    saved.sequence = ++player.saveSequence;
    saved.name = player.name;
    saved.character = player.character;
    saved.position = player.state.position;
    saved.yaw = player.yaw;
    saved.role = player.role;
    // Coalesce autosaves and logout. Only the newest snapshot may be retried.
    auto& pending = m_saves[saved.id];
    pending.leaving = leaving;
    if (!player.history) player.history = std::make_shared<store::SaveHistory>();
    pending.history = player.history;
    // A successful in-flight write only covers changes up to its own snapshot.
    if (pending.writing && pending.replacementSince == Clock::time_point{}) pending.replacementSince = Clock::now();
    pending.latest = std::make_shared<const store::SavedCharacter>(std::move(saved));
    // Publish replacements immediately, even during an older write or retry backoff.
    pending.durable = PublishSave(*pending.latest, leaving, false);
}

bool WorldServer::PublishSave(const store::SavedCharacter& snapshot, bool leaving, bool retry)
{
    if (!m_config.profileTicks) return m_journal.Write(snapshot);
    auto& attempt = m_profile.journal.emplace_back(JournalAttempt{leaving, retry, {}});
    return m_journal.Write(snapshot, &attempt.timing);
}

void WorldServer::SubmitSaves()
{
    for (auto& [id, pending] : m_saves) {
        if (pending.writing || pending.retryAt > m_time) continue;
        if (pending.latest && !pending.durable) {
            pending.durable = PublishSave(*pending.latest, pending.leaving, true);
            if (!pending.durable) {
                ++m_metrics.failed;
                ++m_saveFailures;
                pending.retryAt = m_time + pending.delay;
                pending.delay = std::min(30.0, pending.delay * 2);
                continue;
            }
        }
        if (pending.retryAt > 0) ++m_metrics.retries;
        pending.replacementSince = {};
        pending.writing = true;
        // Time only character writes. Session releases without snapshots still contribute to queue depth.
        auto timing = m_config.profileTicks && pending.latest ? std::make_shared<DatabaseWorker::Timing>() : nullptr;
        m_db->Post([this, id, snapshot = pending.latest, history = pending.history, leaving = pending.leaving, timing](Database& db) -> DatabaseWorker::Reply {
            const bool ok = snapshot ? history->Write(db, snapshot, leaving) : store::ReleaseCharacter(db, id);
            return [this, id, snapshot, ok, leaving, timing] {
                if (timing) m_profile.saves.push_back({leaving, ok, *timing, leaving && ok ? snapshot : nullptr});
                auto& entry = m_saves.at(id);
                if (ok && entry.latest == snapshot) {
                    if (snapshot) m_journal.Confirm(id);
                    m_saves.erase(id);
                    return;
                }
                entry.writing = false;
                if (ok) {
                    entry.since = entry.replacementSince;
                    entry.retryAt = 0;
                    entry.delay = 1;
                } else {
                    ++m_metrics.failed;
                    ++m_saveFailures;
                    MV_ERROR("Save failed for character {}, retry in {}s ({} pending)", id, entry.delay, m_saves.size());
                    entry.retryAt = m_time + entry.delay;
                    entry.delay = std::min(30.0, entry.delay * 2);
                }
            };
        }, timing);
    }
}

void WorldServer::HandleGameplay(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data)
{
    const glm::vec2 position(player.state.position.x, player.state.position.z);
    game::Events events;
    switch (type) {
    case net::MessageType::FinishTalk: {
        net::FinishTalk talk;
        if (!net::Decode(data, talk)) return;
        const game::NpcDef* npc = game::FindNpc(talk.npc);
        // They must really be standing with the NPC (with a little slack for lag).
        if (!npc || glm::distance(position, npc->position) > game::kTalkLeaveDistance + 1.0f) {
            MV_WARN("{} tried to finish talking to '{}' from {:.1f} m away", player.name, talk.npc,
                npc ? glm::distance(position, npc->position) : -1.0f);
            return;
        }
        game::FinishConversation(player.character, talk.npc, events);
        break;
    }
    case net::MessageType::StartChop: {
        net::StartChop chop;
        if (!net::Decode(data, chop)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartChopping(player.character, player.chop, m_trees, chop.tree, position, events);
        break;
    }
    case net::MessageType::StopChop:
        player.chop = {};
        return;
    case net::MessageType::UseGate: {
        net::UseGate use;
        if (!net::Decode(data, use) || use.gate >= m_gates.Count()) return;
        // Within reach of the latch, with a little slack for lag.
        if (glm::distance(position, game::GateMiddle(m_gates.Def(use.gate))) > game::kGateReach + 1.0f) {
            MV_WARN("{} tried to work a gate from too far away", player.name);
            return;
        }
        if (m_gates.Set(use.gate, use.open)) {
            const std::vector<std::uint8_t> message = net::Encode(net::GateStates{m_gates.OpenGates()});
            for (const auto& [peer, id] : m_peerToPlayer) {
                m_net.Send(peer, net::Channel::Reliable, message);
            }
        }
        return;
    }
    case net::MessageType::Attack: {
        net::Attack attack;
        if (!net::Decode(data, attack)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        m_creatures.StartAttack(player.fighter, attack.creature, events);
        break;
    }
    case net::MessageType::StopAttack:
        game::CreatureWorld::StopAttack(player.fighter);
        return;
    case net::MessageType::CastSpell: {
        net::CastSpell m;
        if (!net::Decode(data, m) || m.spell == 0 || m.spell >= game::kSpellCount) return;
        player.Activities().Interrupt(game::ActivityChange::BeginCombat);
        m_creatures.Cast(player.character, player.fighter, static_cast<game::Spell>(m.spell), m.target, events);
        break;
    }
    case net::MessageType::AbandonQuest: {
        net::AbandonQuest m;
        if (!net::Decode(data, m)) return;
        if (!game::AbandonQuest(player.character, m.quest, events)) return;
        MV_INFO("{} abandoned the quest '{}'", player.name, m.quest);
        break;
    }
    case net::MessageType::ChatSay: {
        net::ChatSay say;
        if (net::Decode(data, say)) HandleChat(player, say);
        return;
    }
    case net::MessageType::EquipItem: {
        net::EquipItem m;
        if (!net::Decode(data, m)) return;
        game::Equip(player.character, m.bagSlot, events);
        break;
    }
    case net::MessageType::DropItem: {
        net::DropItem m;
        if (!net::Decode(data, m)) return;
        const glm::vec3 at = player.state.position + glm::vec3(-std::cos(player.yaw), 0.0f, std::sin(player.yaw)) * 0.7f;
        if (game::DropItem(player.character, m.bagSlot, {at.x, m_world->GroundHeight(at.x, at.z, player.state.position.y + 1.0f, 0.0f), at.z},
                player.ground, events)) {
            m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::OpenLoot:
    case net::MessageType::TakeLoot: {
        std::uint32_t creature = 0;
        if (type == net::MessageType::OpenLoot) {
            net::OpenLoot m;
            if (!net::Decode(data, m)) return;
            creature = m.creature;
            const game::Creature* c = m_creatures.Find(creature);
            if (!c || !game::CreatureWorld::CanLoot(player.id, *c)) {
                events.push_back({.type = game::EventType::Message, .text = "There's nothing there to loot.", .warning = true});
            } else if (glm::distance(position, c->position) > game::kLootReach + 0.5f) { // a little slack for lag
                events.push_back({.type = game::EventType::Message, .text = "You're too far away to loot that.", .warning = true});
            }
        } else {
            net::TakeLoot m;
            if (!net::Decode(data, m)) return;
            creature = m.creature;
            m_creatures.TakeLoot(player.id, position, player.character, creature, m.index, events);
        }
        // What's left on it (nothing, if it can't be looted by them).
        net::LootContents contents{creature, {}};
        if (const game::Creature* c = m_creatures.Find(creature); c && game::CreatureWorld::CanLoot(player.id, *c)) contents.items = c->loot;
        m_net.Send(player.peer, net::Channel::Reliable, net::Encode(contents));
        break;
    }
    case net::MessageType::EatItem: {
        net::EatItem m;
        if (!net::Decode(data, m)) return;
        game::Eat(player.character, player.fighter, m.bagSlot, events);
        break;
    }
    case net::MessageType::StartSmelt: {
        net::StartSmelt request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartSmelting(player.character, player.smelt, position, events);
        break;
    }
    case net::MessageType::StopSmelt:
        player.smelt = {};
        return;
    case net::MessageType::StartFish: {
        net::StartFish request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartFishing(player.character, player.fish, position, events);
        break;
    }
    case net::MessageType::StopFish:
        player.fish = {};
        return;
    case net::MessageType::StartCook: {
        net::StartCook request;
        if (!net::Decode(data, request)) return;
        player.Activities().Interrupt(game::ActivityChange::BeginWork);
        game::StartCooking(player.character, player.cook, position, events);
        break;
    }
    case net::MessageType::StopCook:
        player.cook = {};
        return;
    case net::MessageType::ExamineThing: {
        net::ExamineThing m;
        if (!net::Decode(data, m)) return;
        if (game::Examine(player.character, m.id, position, events)) {
            m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        }
        break;
    }
    case net::MessageType::PickUpItem: {
        net::PickUpItem m;
        if (!net::Decode(data, m)) return;
        if (game::PickUp(player.character, player.ground, m.id, position, events)) {
            m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        break;
    }
    case net::MessageType::UnequipItem: {
        net::UnequipItem m;
        if (!net::Decode(data, m)) return;
        game::Unequip(player.character, m.slot, events);
        break;
    }
    case net::MessageType::TakeTool: {
        net::TakeTool m;
        if (!net::Decode(data, m)) return;
        game::TakeFromBelt(player.character, m.kind, events);
        break;
    }
    case net::MessageType::BankDeposit:
    case net::MessageType::BankDepositAll:
    case net::MessageType::BankWithdraw:
    case net::MessageType::BankMove: {
        // The bank is only open across the counter from a teller.
        if (!game::NearTeller(position)) {
            MV_WARN("{} tried to use the bank away from the tellers, at {:.1f}, {:.1f}", player.name, position.x, position.y);
            return;
        }
        if (type == net::MessageType::BankDeposit) {
            net::BankDeposit m;
            if (net::Decode(data, m)) game::BankDeposit(player.character, m.bagSlot, m.count, m.tab, events);
        } else if (type == net::MessageType::BankDepositAll) {
            net::BankDepositAll m;
            if (net::Decode(data, m)) game::BankDepositAll(player.character, m.tab, events);
        } else if (type == net::MessageType::BankWithdraw) {
            net::BankWithdraw m;
            if (net::Decode(data, m)) game::BankWithdraw(player.character, m.slot, m.count, events);
        } else {
            net::BankMove m;
            if (net::Decode(data, m)) game::BankMove(player.character, m.from, m.to, events);
        }
        break;
    }
    case net::MessageType::DevSetup: {
        net::DevSetupMessage dev;
        if (!net::Decode(data, dev)) return;
        if (!m_config.allowSpawnRequests) {
            MV_WARN("{} asked for developer shortcuts on a live server; ignored", player.name);
            return;
        }
        game::ApplyDevSetup(player.character, dev.setup);
        m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        return;
    }
    default:
        return;
    }
    SendEvents(player, events);
}

void WorldServer::BroadcastWeather()
{
    const auto packet = net::Encode(net::Weather{m_time, m_weather.Current()});
    for (const auto& [peer, id] : m_peerToPlayer) m_net.Send(peer, net::Channel::Reliable, packet);
}

void WorldServer::HandleChat(Player& player, const net::ChatSay& say)
{
    constexpr double kChatBurst = 4.0, kChatRefillSeconds = 1.5;
    const std::string text = game::CleanChat(say.text);
    if (text.empty()) return;
    player.chatTokens = std::min(kChatBurst, player.chatTokens + (m_time - player.chatRefilledAt) / kChatRefillSeconds);
    player.chatRefilledAt = m_time;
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
        const auto reply = m_weather.Command(std::string_view(text).substr(8), m_time);
        if (reply.changed) {
            MV_INFO("[admin] {} requested {} -> {}", player.name, text, reply.text);
            BroadcastWeather();
        }
        Tell(player, reply.text);
        return;
    }
    if (!game::CanChat(player.character)) {
        Tell(player, "Complete Speak Up to use general chat.");
        return;
    }
    MV_INFO("[chat] {}: {}", player.name, text);
    if (m_db) {
        m_db->Post([id = player.characterId, name = player.name, text](Database& db) -> DatabaseWorker::Reply {
            store::LogChat(db, id, name, static_cast<int>(net::ChatChannel::Say), text);
            return {};
        });
    }
    // Everyone in the world hears it (the island is small; nearby-only speech can come with bigger places).
    const std::vector<std::uint8_t> line = net::Encode(net::ChatLine{net::ChatChannel::Say, player.name, text});
    for (const auto& [peer, id] : m_peerToPlayer) {
        m_net.Send(peer, net::Channel::Reliable, line);
    }
    if (game::CreditChat(player.character)) {
        m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    }
}

void WorldServer::Tell(const Player& player, const std::string& text)
{
    m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::ChatLine{net::ChatChannel::System, "", text}));
}

void WorldServer::HandleReports(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data)
{
    constexpr double kReportGapSeconds = 30.0;
    const bool staff = player.role != game::Role::Player;
    switch (type) {
    case net::MessageType::OpenedReports: {
        net::OpenedReports m;
        if (net::Decode(data, m) && game::CanReport(player.character) && game::CreditOpenReports(player.character)) {
            m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
        }
        return;
    }
    case net::MessageType::SubmitReport: {
        net::SubmitReport m;
        if (!net::Decode(data, m)) return;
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
        if (!m_db) {
            Tell(player, "Reports can't be sent on this server (it has no database).");
            return;
        }
        if (m_time - player.lastReportAt < kReportGapSeconds) {
            Tell(player, "You've just sent a report. Wait a little before sending another.");
            return;
        }
        player.lastReportAt = m_time;
        MV_INFO("[report] {} reported {} ({})", player.name, reported, game::ReportCategoryName(m.category));
        auto alive = m_alive;
        m_db->Post([this, alive, id = player.id, characterId = player.characterId, name = player.name, reported, category = m.category,
                       description](Database& db) -> DatabaseWorker::Reply {
            const store::ReportResult result = store::FileReport(db, characterId, name, reported, category, description);
            return [this, alive, id, reported, result] {
                if (!*alive) return;
                const auto it = m_players.find(id);
                if (it == m_players.end() || it->second.peer == 0) return;
                switch (result) {
                case store::ReportResult::Filed:
                    Tell(it->second, "Thank you. Your report about " + reported + " has been sent to the staff.");
                    // Staff in the world see it straight away.
                    for (const auto& [staffId, staff] : m_players) {
                        if (staff.peer != 0 && staff.role != game::Role::Player) SendReports(staffId);
                    }
                    break;
                case store::ReportResult::NoSuchCharacter: Tell(it->second, "There's no one called " + reported + "."); it->second.lastReportAt = -1000.0; break;
                case store::ReportResult::Yourself: Tell(it->second, "You can't report yourself."); it->second.lastReportAt = -1000.0; break;
                case store::ReportResult::Failed: Tell(it->second, "Your report couldn't be sent. Please try again later."); it->second.lastReportAt = -1000.0; break;
                }
            };
        });
        return;
    }
    case net::MessageType::RequestReports: {
        net::RequestReports m;
        if (!net::Decode(data, m)) return;
        if (!staff) {
            MV_WARN("{} asked for the reports without being staff", player.name);
            return;
        }
        SendReports(player.id);
        return;
    }
    case net::MessageType::UpdateReport: {
        net::UpdateReport m;
        if (!net::Decode(data, m)) return;
        if (!staff) {
            MV_WARN("{} tried to change a report without being staff", player.name);
            return;
        }
        if (!m_db) return;
        const std::string note = game::CleanReportText(m.note);
        MV_INFO("[report] {} set report {} to {}", player.name, m.id, game::ReportStatusName(m.status));
        auto alive = m_alive;
        m_db->Post([this, alive, id = player.id, staffName = player.name, m, note](Database& db) -> DatabaseWorker::Reply {
            const bool ok = store::UpdateReport(db, m.id, m.status, note, staffName);
            return [this, alive, id, ok, report = m.id] {
                if (!*alive) return;
                const auto it = m_players.find(id);
                if (it == m_players.end() || it->second.peer == 0) return;
                Tell(it->second, ok ? "Report #" + std::to_string(report) + " saved." : "Report #" + std::to_string(report) + " couldn't be saved.");
                SendReports(id);
            };
        });
        return;
    }
    default:
        return;
    }
}

void WorldServer::SendReports(std::uint32_t playerId)
{
    if (!m_db) {
        const auto it = m_players.find(playerId);
        if (it != m_players.end()) m_net.Send(it->second.peer, net::Channel::Reliable, net::Encode(net::ReportList{}));
        return;
    }
    auto alive = m_alive;
    m_db->Post([this, alive, playerId](Database& db) -> DatabaseWorker::Reply {
        net::ReportList list{store::ListReports(db, net::kMaxReportsListed)};
        return [this, alive, playerId, list = std::move(list)] {
            if (!*alive) return;
            const auto it = m_players.find(playerId);
            if (it == m_players.end() || it->second.peer == 0 || it->second.role == game::Role::Player) return;
            m_net.Send(it->second.peer, net::Channel::Reliable, net::Encode(list));
        };
    });
}

void WorldServer::UpdateGameplay(double tickSeconds)
{
    game::Events world;
    m_trees.Update(static_cast<float>(tickSeconds), world);
    // Fighting: everyone who's here takes part (creatures can go for anyone near them).
    std::vector<game::CreatureWorld::Combatant> fighters;
    std::vector<game::Events> fighterEvents(m_players.size());
    std::vector<Player*> fighterPlayers;
    for (auto& [id, player] : m_players) {
        if (player.peer == 0) continue;
        game::CreatureWorld::Combatant c;
        c.id = id;
        c.position = {player.state.position.x, player.state.position.z};
        c.character = &player.character;
        c.fighter = &player.fighter;
        c.own = &fighterEvents[fighters.size()];
        fighters.push_back(c);
        fighterPlayers.push_back(&player);
    }
    m_creatures.Update(static_cast<float>(tickSeconds), fighters, m_gameRandom, world);
    for (std::size_t i = 0; i < fighters.size(); ++i) {
        Player& player = *fighterPlayers[i];
        if (fighters[i].died) {
            // Wakes up back at the start.
            player.state.position = m_rules.spawn;
            player.state.velocity = glm::vec3(0.0f);
            player.queue.clear();
            player.respawned = true;
            player.Activities().Interrupt(game::ActivityChange::Reset);
            MV_INFO("{} was killed; back to the start", player.name);
        }
        SendEvents(player, fighterEvents[i]);
    }

    // Resolve deaths before a work timer can pay out on this tick.
    for (auto& [id, player] : m_players) {
        if (player.ground.Update(static_cast<float>(tickSeconds)) && player.peer != 0) {
            m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GroundState{player.ground.items}));
        }
        if (player.smelt.active && player.peer != 0) {
            game::Events smeltEvents;
            game::UpdateSmelting(player.character, player.smelt, {player.state.position.x, player.state.position.z}, static_cast<float>(tickSeconds), smeltEvents);
            SendEvents(player, smeltEvents);
        }
        if (player.fish.active && player.peer != 0) {
            game::Events fishEvents;
            game::UpdateFishing(player.character, player.fish, {player.state.position.x, player.state.position.z}, static_cast<float>(tickSeconds), m_gameRandom, fishEvents);
            SendEvents(player, fishEvents);
        }
        if (player.cook.active && player.peer != 0) {
            game::Events cookEvents;
            game::UpdateCooking(player.character, player.cook, {player.state.position.x, player.state.position.z}, static_cast<float>(tickSeconds), cookEvents);
            SendEvents(player, cookEvents);
        }
    }
    for (auto& [id, player] : m_players) {
        if (player.peer == 0 || player.chop.tree < 0) {
            continue;
        }
        game::Events own;
        game::UpdateChopping(player.character, player.chop, m_trees, {player.state.position.x, player.state.position.z},
            static_cast<float>(tickSeconds), m_gameRandom, own, world);
        SendEvents(player, own);
    }
    for (auto& [id, player] : m_players) {
        // Disconnect sets the action to idle. Keep it frozen until admission or expiry,
        // just like the combat simulation above.
        if (player.peer == 0) continue;
        const bool mining = player.chop.tree >= 0 && m_trees.Info(static_cast<std::uint32_t>(player.chop.tree)).rock;
        player.action = mining                  ? net::Action::Mining
                        : player.chop.tree >= 0 ? net::Action::Chopping
                        : player.fighter.swinging ? net::Action::Fighting
                        : player.fish.active      ? net::Action::Fishing
                        : player.cook.active      ? net::Action::Cooking
                                                  : net::Action::None;
    }
    // Trees falling and growing back: everyone hears about it.
    if (!world.empty()) {
        const std::vector<std::uint8_t> message = net::Encode(net::GameEvents{world});
        for (const auto& [peer, id] : m_peerToPlayer) {
            m_net.Send(peer, net::Channel::Reliable, message);
        }
    }
}

void WorldServer::SendEvents(Player& player, const game::Events& events)
{
    if (events.empty() || player.peer == 0) {
        return;
    }
    // Progress first, so the events can be shown against the character as it now is.
    m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::Progress{player.character}));
    m_net.Send(player.peer, net::Channel::Reliable, net::Encode(net::GameEvents{events}));
}

void WorldServer::HandleInput(Player& player, const net::Input& input)
{
    for (const net::MoveCommand& command : input.commands) {
        if (command.sequence > player.lastQueued) {
            player.queue.push_back(net::Sanitized(command));
            player.lastQueued = command.sequence;
        }
    }
}

void WorldServer::RunCommands(Player& player)
{
    double queued = 0.0;
    for (const net::MoveCommand& c : player.queue) {
        queued += c.deltaSeconds;
    }
    if (queued > kMaxQueuedSeconds) {
        MV_WARN("{} sent {:.1f}s of movement at once; dropping it", player.name, queued);
        player.queue.clear();
        return;
    }

    // Run commands only as fast as real time passes, so a client can't move faster by sending more of them.
    while (!player.queue.empty() && player.queue.front().deltaSeconds <= player.timeBudget + 1e-6) {
        const net::MoveCommand command = player.queue.front();
        player.queue.pop_front();
        player.timeBudget -= command.deltaSeconds;
        // A held direction can be the tail of the approach to the work site.
        const bool moving = glm::length(command.direction) > 0.0f;
        if ((moving && !player.moving) || command.jump) {
            game::Events stopped;
            player.Activities().Interrupt(game::ActivityChange::Move, &stopped);
            SendEvents(player, stopped);
        }
        player.moving = moving;
        if (net::SimulateMove(player.state, command, *m_world, m_rules)) {
            player.respawned = true;
            player.Activities().Interrupt(game::ActivityChange::Reset);
            MV_INFO("{} fell into the sea; back to the start", player.name);
        }
        player.lastRun = command.sequence;
        player.yaw = command.yaw;
    }
    // Sent across the sea (or fallen into it on the wrong side): put where they belong.
    const glm::vec2 here(player.state.position.x, player.state.position.z);
    if (const std::optional<glm::vec2> to = game::WrongLand(player.character, here, {m_rules.spawn.x, m_rules.spawn.z})) {
        player.state.position = glm::vec3(to->x, m_world->GroundHeight(to->x, to->y, 1000.0f, 0.0f), to->y);
        player.state.velocity = glm::vec3(0.0f);
        player.respawned = true;
        player.Activities().Interrupt(game::ActivityChange::Reset);
    }
}

net::EntityState WorldServer::EntityOf(const Player& player) const
{
    net::EntityState e;
    e.id = player.id;
    e.position = player.state.position;
    e.yaw = player.yaw;
    e.speed = glm::length(glm::vec2(player.state.velocity.x, player.state.velocity.z));
    e.grounded = player.state.grounded;
    e.action = player.action;
    e.gear = game::PackGear(player.character);
    return e;
}

void WorldServer::SendUpdates()
{
    // Charge packet construction to assembly, and encryption, queueing and flush to delivery.
    auto mark = m_config.profileTicks ? Clock::now() : Clock::time_point{};
    const auto finish = [&](double& stage) {
        if (!m_config.profileTicks) return;
        const auto now = Clock::now();
        stage += std::chrono::duration<double, std::milli>(now - mark).count();
        mark = now;
    };
    net::InterestGrid grid;
    std::unordered_map<std::uint32_t, glm::vec2> positions;
    std::unordered_map<std::uint32_t, game::PhaseView> phases;
    positions.reserve(m_players.size());
    phases.reserve(m_players.size());
    for (const auto& [id, player] : m_players) {
        const glm::vec2 p(player.state.position.x, player.state.position.z);
        grid.Insert(id, p);
        positions[id] = p;
        phases.try_emplace(id, player.character, p);
    }

    finish(m_profile.visibility);
    std::unordered_map<std::uint32_t, net::EntityState> entities;
    entities.reserve(m_players.size());
    for (const auto& [id, player] : m_players) entities.emplace(id, EntityOf(player));
    net::Snapshot snapshot;
    snapshot.entities.reserve(net::kMaxEntitiesPerSnapshot);
    finish(m_profile.assembly);
    const auto tick = static_cast<std::uint32_t>(m_tickCount);
    for (auto& [id, player] : m_players) {
        if (player.peer == 0) {
            continue;
        }
        const auto send = [&](net::Channel channel, const auto& message) {
            const auto bytes = net::Encode(message);
            finish(m_profile.assembly);
            m_net.Send(player.peer, channel, bytes);
            finish(m_profile.delivery);
        };
        // Players at different points in the story don't see each other in places that look different to them.
        const auto& viewer = phases.at(id);
        const auto canSee = [&](std::uint32_t other) { return viewer.Matches(phases.at(other)); };
        const net::InterestChange change = net::UpdateInterest(id, positions[id], grid, positions, player.known, canSee);
        finish(m_profile.visibility);
        for (const std::uint32_t gone : change.left) {
            send(net::Channel::Reliable, net::EntityLeave{gone});
        }
        for (const std::uint32_t other : change.entered) {
            const Player& o = m_players.at(other);
            net::EntityEnter enter;
            enter.name = o.name;
            enter.appearance = o.appearance;
            enter.role = o.role;
            enter.state = entities.at(other);
            send(net::Channel::Reliable, enter);
        }

        // Everyone in view, a packet at a time.
        snapshot.entities.clear();
        snapshot.serverTick = tick;
        for (const std::uint32_t other : player.known) {
            snapshot.entities.push_back(entities.at(other));
            if (snapshot.entities.size() == net::kMaxEntitiesPerSnapshot) {
                send(net::Channel::Unreliable, snapshot);
                snapshot.entities.clear();
            }
        }
        if (!snapshot.entities.empty() || player.known.empty()) {
            send(net::Channel::Unreliable, snapshot);
        }

        // The creatures, a few times a second (there are few of them, so everyone hears about all they can see).
        if (m_tickCount % 2 == 0) {
            send(net::Channel::Unreliable, net::CreaturesFor(m_creatures, player.fighter, player.character, player.id));
        }

        net::PlayerState state;
        state.serverTick = tick;
        state.lastSequence = player.lastRun;
        state.state = player.state;
        state.respawned = player.respawned;
        player.respawned = false;
        // Respawns must arrive, so the client doesn't keep predicting from the cliff edge.
        send(state.respawned ? net::Channel::Reliable : net::Channel::Unreliable, state);
    }
    m_net.Flush();
    finish(m_profile.delivery);
}

void WorldServer::Reject(std::uint32_t peer, net::RejectReason reason, const std::string& message)
{
    m_net.Send(peer, net::Channel::Reliable, net::Encode(net::Reject{reason, message}));
    m_net.Disconnect(peer);
}

void WorldServer::RemovePlayer(std::uint32_t id, const char* why)
{
    const auto it = m_players.find(id);
    if (it == m_players.end()) {
        return;
    }
    MV_INFO("{} (player {}) left the world: {}", it->second.name, id, why);
    Save(it->second, true);
    if (it->second.characterId) m_autosaves.Release(it->second.nextAutosave);
    if (it->second.peer != 0) {
        m_peerToPlayer.erase(it->second.peer);
    }
    m_players.erase(it); // others are told when their interest next updates
}

std::string WorldServer::CleanName(const std::string& requested, std::uint32_t id) const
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
