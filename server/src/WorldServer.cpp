#include "WorldServer.h"

#include "miravelle/shared/Log.h"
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
// More queued than this (seconds of movement) means the client is far ahead or misbehaving: drop the backlog.
constexpr double kMaxQueuedSeconds = 2.0;

} // namespace

WorldServer::WorldServer(const ServerConfig& config, std::unique_ptr<CollisionWorld> world, const net::WorldRules& rules,
    std::vector<game::TreeInfo> trees, const std::vector<game::CreatureSpawn>& spawns)
    : m_config(config)
    , m_persistence(config.autosaveSeconds, config.tickRate, m_metrics, config.profileTicks ? &m_profile : nullptr)
    , m_world(std::move(world))
    , m_rules(rules)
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
    for (const auto& [peer, id] : m_sessions.Peers()) m_net.Send(peer, net::Channel::Reliable, message);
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
    m_sessions.DisconnectAll();

    // Include disconnected characters still in grace. Journal every final snapshot
    // before starting the retry budget, even if PostgreSQL is already unavailable.
    for (auto& [id, player] : m_players) Save(player, true);
    ShutdownResult result;
    if (m_db) result = m_persistence.Drain(*m_db, m_time, [this] { m_sessions.ServiceShutdown(); });

    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    if (result.Clean()) {
        MV_INFO("world_shutdown state=clean pending_saves=0 db_jobs=0 elapsed_ms={}", elapsed);
    } else {
        MV_ERROR("world_shutdown state=timeout pending_saves={} unconfirmed={} journaled={} db_jobs={} elapsed_ms={}",
            result.pending, result.unconfirmed, result.journaled, result.jobs, elapsed);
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
    if (m_db && !m_persistence.BeginWorld(*m_db, m_config.journalRoot)) {
        MV_ERROR("Could not claim the world database. Check migrations and other running world servers.");
        return false;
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
    const double oldest = m_persistence.OldestSeconds(now);
    auto& w = m_metrics;
    w.Record(tickMs, budgetMs, m_dbJobs, oldest);
    const double seconds = std::chrono::duration<double>(now - m_windowStart).count();
    if (seconds < 5.0) return;

    std::vector<std::uint32_t> rtt;
    rtt.reserve(ConnectedCount());
    for (const auto& [peer, id] : m_sessions.Peers()) rtt.push_back(m_net.RoundTripMs(peer));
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
        m_sessions.HandleEvent(event);
    }
    m_events.clear();
    // A resume received on the last grace tick takes precedence over expiry.
    m_sessions.Expire();

    for (auto& [id, player] : m_players) {
        if (player.peer != 0) {
            player.timeBudget = std::min(player.timeBudget + tickSeconds, kMaxTimeBudget);
            RunCommands(player);
        }
    }
    UpdateGameplay(tickSeconds);

    if (m_db) {
        // Deliver tickets, reports and confirmations here, before scheduling autosaves.
        m_persistence.Poll(*m_db, m_time);
        for (auto& [id, player] : m_players) {
            if (!m_persistence.Due(player.persistence, m_tickCount)) continue;
            Save(player);
            ++m_autosavesThisTick;
        }
        m_persistence.Submit(*m_db);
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

void WorldServer::Save(Player& player, bool leaving)
{
    if (!m_db || player.persistence.Id() == 0) {
        return;
    }
    store::SavedCharacter saved;
    saved.name = player.name;
    saved.character = player.character;
    saved.position = player.state.position;
    saved.yaw = player.yaw;
    saved.role = player.role;
    m_persistence.Save(player.persistence, std::move(saved), leaving);
}

void WorldServer::BroadcastWeather()
{
    const auto packet = net::Encode(net::Weather{m_time, m_weather.Current()});
    for (const auto& [peer, id] : m_sessions.Peers()) m_net.Send(peer, net::Channel::Reliable, packet);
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
        for (const auto& [peer, id] : m_sessions.Peers()) {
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

} // namespace mv
