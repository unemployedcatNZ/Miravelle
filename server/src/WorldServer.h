#pragma once

#include "AntiCheat.h"
#include "CharacterPersistence.h"
#include "Database.h"
#include "Store.h"
#include "WorldMetrics.h"
#include "WorldReplication.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/Gates.h"
#include "miravelle/shared/world/WorldClock.h"
#include "miravelle/shared/game/Activities.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace mv {

struct ServerConfig {
    int tickRate = net::kTickRate; // simulation updates per second
    std::uint16_t port = net::kDefaultPort;
    std::size_t maxPlayers = 100;
    bool profileTicks = false; // detailed timing for the load driver
    // Developer servers only (--dev): let clients choose where they start, for the client's --spawn option.
    bool allowSpawnRequests = false;
    // A character whose connection drops stays in the world this long, so the player can reconnect to it.
    double resumeGraceSeconds = 60.0;
    // A connection that doesn't say Hello in this time is closed.
    double helloTimeoutSeconds = 5.0;
    // Let players in without a login ticket, as unsaved guests (developer servers and tests).
    bool allowGuests = false;
    // The database, for login tickets and saving characters. Empty: no database, so guests only.
    std::string databaseConnection;
    std::filesystem::path journalRoot;
    // The server's identity key; without one a new key is made each run.
    std::optional<net::ServerIdentity> identity;
    bool loopbackOnly = false;
    double autosaveSeconds = 60.0;
    // Quest and NPC files, reloaded whenever they change (developer servers only). Empty: never reloaded.
    std::string watchContent;
    // Where the world's clock starts (WorldClock.h). Left out: the real time, so the sky carries on over a restart.
    std::optional<double> worldClock;
};

// The authoritative world server. It owns the true state of the world;
// clients only send requests and display what the server tells them.
class WorldServer {
public:
    WorldServer(const ServerConfig& config, std::unique_ptr<CollisionWorld> world, const net::WorldRules& rules,
        std::vector<game::TreeInfo> trees = {}, const std::vector<game::CreatureSpawn>& spawns = game::TutorialSpawns());
    ~WorldServer();

    // Opens the port. Returns false if it's already in use.
    bool Start();

    // Runs the fixed-rate simulation loop until Stop() is called.
    // Optional observer runs on the world thread after each tick, outside the timed work.
    void Run(const std::function<void(double tickMs)>& observe = {});
    using JournalAttempt = CharacterPersistence::JournalAttempt;
    using SaveAttempt = CharacterPersistence::SaveAttempt;
    struct TickProfile : CharacterPersistence::Profile, replication::Profile {
        double simulation = 0; // milliseconds
    };
    const TickProfile& LastProfile() const { return m_profile; }
    struct Activity {
        std::uint32_t sent, received;
        int moving = 0, fighting = 0, gathering = 0;
        std::size_t visiblePairs = 0;
        std::size_t autosaves = 0, dbJobs = 0;
    };
    Activity MeasureActivity() const;

    // Safe to call from a signal handler or another thread.
    void Stop() { m_running.store(false); }

    // Call on the world thread after Run returns. Destruction is a fallback
    // for callers that drive Tick directly. A second call returns the same result.
    using ShutdownResult = CharacterPersistence::ShutdownResult;
    ShutdownResult Shutdown();

    // One step of the world: network in, simulation, network out. Run() calls this; tests can too.
    void Tick();

    std::uint64_t Compatibility() const { return game::CompatibilityId(m_worldHash); }
    std::size_t PlayerCount() const { return m_players.size(); } // including ones waiting to reconnect
    std::size_t ConnectedCount() const { return m_sessions.Peers().size(); }
    std::size_t SaveFailures() const { return m_persistence.Failures(); }
    std::size_t PendingSaves() const { return m_persistence.Pending(); }
    double Time() const { return m_time; }
    // The time of day everyone in the world goes by.
    double WorldClock() const { return m_clockStart + m_time; }
    const game::TreeField& Trees() const { return m_trees; }
    const game::Gates& Gates() const { return m_gates; }
    const game::CreatureWorld& Creatures() const { return m_creatures; }

    // Moves an item's market price (below 0 means back to its base value): kept in the database and sent to everyone.
    // This is where whatever ends up moving prices (trading, a timer, staff) will call.
    void SetPrice(const std::string& item, int price);

private:
    struct Player {
        std::uint32_t id = 0;
        std::uint32_t peer = 0; // 0 while disconnected (waiting to be resumed)
        std::string name;
        std::uint8_t appearance = 0;
        std::uint64_t resumeToken = 0;
        CharacterState state;
        float yaw = 0.0f;
        net::Action action = net::Action::None;
        std::deque<net::MoveCommand> queue; // commands received, not yet run
        std::uint32_t lastQueued = 0;       // newest sequence received
        std::uint32_t lastRun = 0;          // newest sequence run
        double timeBudget = 0.0;            // seconds of movement they may still run (stops speeding up time)
        double lingerUntil = 0.0;
        replication::View view;
        game::Character character = game::NewCharacter();
        game::Chopping chop;
        game::Smelting smelt;
        game::Fishing fish;
        game::Cooking cook;
        game::GroundItems ground; // what they've dropped (only they see it; not saved)
        game::Fighter fighter;
        game::ActivityState Activities() { return {chop, smelt, fish, cook, fighter}; }
        bool moving = false;
        CharacterPersistence::Session persistence;
        std::int64_t accountId = 0; // 0 for guests
        game::Role role = game::Role::Player;
        anticheat::Watch watch;
        // Chat flood control: a few lines at once, then one every kChatRefillSeconds.
        double chatTokens = 4.0;
        double chatRefilledAt = 0.0;
        double lastReportAt = -1000.0; // a report every kReportGapSeconds at most
    };

    // Handler instances live for the whole world. Only the simulation thread
    // dispatches packets or runs worker replies. Sessions alone changes peer bindings.
    class Sessions {
    public:
        explicit Sessions(WorldServer& server) : m_server(server) {}
        const std::unordered_map<std::uint32_t, std::uint32_t>& Peers() const { return m_peerToPlayer; }
        void HandleEvent(const net::NetEvent& event);
        void Expire();
        void DisconnectAll();
        void ServiceShutdown();
        // Saves someone and puts them out of the world, telling them why. They can't resume; `id` is gone afterwards.
        void Kick(std::uint32_t id, const std::string& message);

    private:
        WorldServer& m_server;
        std::mt19937_64 m_random{std::random_device{}()};
        std::uint32_t m_nextPlayerId = 1;
        std::unordered_map<std::uint32_t, std::uint32_t> m_peerToPlayer;
        std::unordered_map<std::uint32_t, double> m_awaitingHello;
        std::unordered_set<std::uint32_t> m_awaitingTicket;

        bool Compatible(std::uint32_t peer, std::uint64_t compatibility);
        void HandleHello(std::uint32_t peer, const net::Hello& hello);
        void ArriveWithTicket(std::uint32_t peer, const std::optional<store::SavedCharacter>& saved, store::Admission admission,
            std::uint32_t loadedVersion, std::uint64_t compatibility);
        void Admit(std::uint32_t peer, Player& player, bool resumed);
        void Reject(std::uint32_t peer, net::RejectReason reason, const std::string& message);
        void RemovePlayer(std::uint32_t id, const char* why);
        static std::string CleanName(const std::string& requested, std::uint32_t id);
    };

    class Gameplay {
    public:
        explicit Gameplay(WorldServer& server) : m_server(server) {}
        void Dispatch(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data);

    private:
        WorldServer& m_server;
        void HandleInput(Player& player, const net::Input& input);
        void Malformed(Player& player);
    };

    class Community {
    public:
        explicit Community(WorldServer& server) : m_server(server) {}
        // False only for unrelated message types. Malformed requests are consumed.
        bool TryHandle(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data);
        void Tell(const Player& player, const std::string& text);
        void TellStaff(const std::string& text);
        void ShowStaffReports(); // brings the list up to date for every Mod and Admin in the world

    private:
        WorldServer& m_server;
        void HandleChat(Player& player, const net::ChatSay& say);
        bool TryTestCommand(Player& player, std::string_view text); // false: not one of these commands
        void Submit(Player& player, const net::SubmitReport& report);
        void Update(Player& player, const net::UpdateReport& report);
        void SendReports(std::uint32_t playerId);
    };

    using Clock = std::chrono::steady_clock;

    // Fair play: notices what the real game would never send, and removes people who keep sending it.
    class Guard {
    public:
        explicit Guard(WorldServer& server) : m_server(server) {}
        double Now() const;
        // Whether to handle a message at all (false: this player is sending far too many).
        bool Allow(Player& player, net::MessageType type);
        void Caught(Player& player, anticheat::Offence offence);
        // Acts on everything noticed. Once a tick, when nothing holds on to a player.
        void Enforce();
        void ResumeReports();
        std::size_t PendingRemovals() const { return m_pending.size(); }
        // Handles a staff command typed in chat. False if it isn't one.
        bool TryCommand(Player& player, std::string_view text);

    private:
        WorldServer& m_server;
        Clock::time_point m_started = Clock::now();
        void Record(const Player& player, store::CheatAction action, const std::string& detail);
        void File(const Player& player, const std::string& detail);
        void RemoveAccount(std::int64_t accountId, const std::string& message);
        struct PendingRemoval {
            store::Removal event;
            bool durable = false, recorded = false, running = false;
            double retryAt = 0.0;
        };
        std::map<std::string, PendingRemoval> m_pending;
        void SubmitRemovals(double now);
    };

    void Save(Player& player, bool leaving = false);
    void RecordMetrics(Clock::time_point now, double tickMs);
    WorldMetrics m_metrics;
    std::size_t m_autosavesThisTick = 0, m_dbJobs = 0;
    Clock::time_point m_windowStart;
    std::string m_previousAlerts = "none";
    void BroadcastPrices();
    void RunCommands(Player& player);
    void UpdateGameplay(double tickSeconds);
    void UpdateCombat(float seconds, game::Events& world);
    void BroadcastWeather();
    // Sends the player what happened and, if anything did, their character as it is now.
    void SendEvents(Player& player, const game::Events& events);
    void SendUpdates();

    ServerConfig m_config;
    TickProfile m_profile;
    CharacterPersistence m_persistence; // must outlive m_db and its last jobs
    std::unique_ptr<CollisionWorld> m_world;
    net::WorldRules m_rules;
    std::uint64_t m_worldHash = 0;
    net::NetServer m_net;
    std::atomic<bool> m_running{false};
    std::uint64_t m_tickCount = 0;
    double m_time = 0.0;
    double m_clockStart = worldclock::Now();
    game::DailyLife m_lives; // where the people of the world are
    std::mt19937 m_gameRandom;
    weather::Cycle m_weather{std::random_device{}()};
    game::TreeField m_trees;
    game::CreatureWorld m_creatures;
    game::Gates m_gates; // open and closed by players; everyone shares them

    std::map<std::uint32_t, Player> m_players; // active and reconnecting characters
    std::vector<net::NetEvent> m_events;
    Sessions m_sessions{*this};
    Gameplay m_gameplay{*this};
    Community m_community{*this};
    Guard m_guard{*this};
    std::optional<ShutdownResult> m_shutdown;
    std::unique_ptr<DatabaseWorker> m_db;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true); // database replies check this first
    std::unique_ptr<game::ContentWatcher> m_contentWatcher; // developer servers: reload quests when their files change
    double m_lastContentCheck = 0.0;
    void ReloadContentIfChanged();
};

} // namespace mv
