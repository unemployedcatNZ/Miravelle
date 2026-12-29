#pragma once

#include "AutosaveSchedule.h"
#include "Database.h"
#include "Store.h"
#include "SaveJournal.h"
#include "WorldMetrics.h"

#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"
#include "miravelle/shared/net/Movement.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"
#include "miravelle/shared/world/CollisionWorld.h"
#include "miravelle/shared/world/Gates.h"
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
    struct JournalAttempt {
        bool leaving, retry;
        SaveJournal::Timing timing;
    };
    struct SaveAttempt {
        bool leaving, success;
        DatabaseWorker::Timing timing;
        std::shared_ptr<const store::SavedCharacter> finalSnapshot; // profiling only, for post-shutdown verification
    };
    struct TickProfile {
        std::vector<SaveAttempt> saves; // replies delivered this tick
        std::vector<JournalAttempt> journal;
        double simulation = 0, visibility = 0, assembly = 0, delivery = 0; // milliseconds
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
    struct ShutdownResult {
        std::size_t pending = 0, jobs = 0;
        bool Clean() const { return pending == 0 && jobs == 0; }
    };
    ShutdownResult Shutdown();

    // One step of the world: network in, simulation, network out. Run() calls this; tests can too.
    void Tick();

    std::uint64_t Compatibility() const { return game::CompatibilityId(m_worldHash); }
    std::size_t PlayerCount() const { return m_players.size(); } // including ones waiting to reconnect
    std::size_t ConnectedCount() const { return m_peerToPlayer.size(); }
    std::size_t SaveFailures() const { return m_saveFailures; }
    std::size_t PendingSaves() const { return m_saves.size(); }
    double Time() const { return m_time; }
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
        bool respawned = false;             // since the last PlayerState
        double lingerUntil = 0.0;
        std::unordered_set<std::uint32_t> known; // characters this player has been told about
        game::Character character = game::NewCharacter();
        game::Chopping chop;
        game::Smelting smelt;
        game::Fishing fish;
        game::Cooking cook;
        game::GroundItems ground; // what they've dropped (only they see it; not saved)
        game::Fighter fighter;
        game::ActivityState Activities() { return {chop, smelt, fish, cook, fighter}; }
        bool moving = false;
        std::string session;
        std::int64_t saveSequence = 0;
        std::shared_ptr<store::SaveHistory> history;
        std::int64_t characterId = 0; // 0: a guest, never saved
        game::Role role = game::Role::Player;
        std::uint64_t nextAutosave = 0;
        // Chat flood control: a few lines at once, then one every kChatRefillSeconds.
        double chatTokens = 4.0;
        double chatRefilledAt = 0.0;
        double lastReportAt = -1000.0; // a report every kReportGapSeconds at most
    };

    void HandleEvent(const net::NetEvent& event);
    bool Compatible(std::uint32_t peer, std::uint64_t compatibility);
    void HandleHello(std::uint32_t peer, const net::Hello& hello);
    // A login ticket came back from the database.
    void ArriveWithTicket(std::uint32_t peer, const std::optional<store::SavedCharacter>& saved, store::Admission admission,
        std::uint32_t loadedVersion, std::uint64_t compatibility);
    // Gives this connection the character and tells the client everything about it.
    void Admit(std::uint32_t peer, Player& player, bool resumed);
    bool PublishSave(const store::SavedCharacter& snapshot, bool leaving, bool retry);
    void Save(Player& player, bool leaving = false);
    void SubmitSaves();
    using Clock = std::chrono::steady_clock;
    void RecordMetrics(Clock::time_point now, double tickMs);
    WorldMetrics m_metrics;
    std::size_t m_autosavesThisTick = 0, m_dbJobs = 0;
    Clock::time_point m_windowStart;
    std::string m_previousAlerts = "none";
    struct PendingSave {
        Clock::time_point since = Clock::now();
        Clock::time_point replacementSince{};
        std::shared_ptr<const store::SavedCharacter> latest;
        std::shared_ptr<store::SaveHistory> history; // outlives the player during logout
        bool durable = false;
        bool leaving = false;
        bool writing = false;
        double retryAt = 0;
        double delay = 1;
    };
    std::size_t m_saveFailures = 0;
    std::map<std::int64_t, PendingSave> m_saves;
    void BroadcastPrices();
    void HandleInput(Player& player, const net::Input& input);
    void Reject(std::uint32_t peer, net::RejectReason reason, const std::string& message);
    void RemovePlayer(std::uint32_t id, const char* why);
    void RunCommands(Player& player);
    void HandleGameplay(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data);
    void UpdateGameplay(double tickSeconds);
    void BroadcastWeather();
    void HandleChat(Player& player, const net::ChatSay& say);
    // Opening the report window, sending a report, and (Mods and Admins) going through them.
    void HandleReports(Player& player, net::MessageType type, const std::vector<std::uint8_t>& data);
    // Tells one player something in their chat box, as the game.
    void Tell(const Player& player, const std::string& text);
    // Sends a Mod or Admin the newest reports.
    void SendReports(std::uint32_t playerId);
    // Sends the player what happened and, if anything did, their character as it is now.
    void SendEvents(Player& player, const game::Events& events);
    void SendUpdates();
    net::EntityState EntityOf(const Player& player) const;
    std::string CleanName(const std::string& requested, std::uint32_t id) const;

    ServerConfig m_config;
    TickProfile m_profile;
    AutosaveSchedule m_autosaves;
    std::unique_ptr<CollisionWorld> m_world;
    net::WorldRules m_rules;
    std::uint64_t m_worldHash = 0;
    net::NetServer m_net;
    std::atomic<bool> m_running{false};
    std::uint64_t m_tickCount = 0;
    double m_time = 0.0;
    std::mt19937_64 m_random;
    std::mt19937 m_gameRandom;
    weather::Cycle m_weather{std::random_device{}()};
    game::TreeField m_trees;
    game::CreatureWorld m_creatures;
    game::Gates m_gates; // open and closed by players; everyone shares them

    std::map<std::uint32_t, Player> m_players;                     // by player id
    std::unordered_map<std::uint32_t, std::uint32_t> m_peerToPlayer; // connection -> player id
    std::unordered_map<std::uint32_t, double> m_awaitingHello;     // connection -> when it connected
    std::uint32_t m_nextPlayerId = 1;
    std::vector<net::NetEvent> m_events;
    std::unordered_set<std::uint32_t> m_awaitingTicket; // connections whose ticket the database is checking
    std::optional<ShutdownResult> m_shutdown;
    SaveJournal m_journal;
    std::unique_ptr<DatabaseWorker> m_db;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true); // database replies check this first
    std::unique_ptr<game::ContentWatcher> m_contentWatcher; // developer servers: reload quests when their files change
    double m_lastContentCheck = 0.0;
    void ReloadContentIfChanged();
};

} // namespace mv
