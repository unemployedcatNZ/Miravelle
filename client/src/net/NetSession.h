#pragma once

#include "miravelle/shared/net/Interpolation.h"
#include "miravelle/shared/net/Protocol.h"
#include "miravelle/shared/net/Transport.h"
#include "net/KnownServers.h"

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mv {

// The client's connection to the world server: joining, staying joined (reconnecting after a drop),
// sending our movement, and keeping track of the other characters the server tells us about.
class NetSession {
public:
    enum class Status {
        Idle,         // no character selected
        Offline,      // explicit local play
        Connecting,   // trying to reach the server
        Synchronizing, // admitted, waiting for authoritative character progress
        Joined,       // ready for gameplay
        Reconnecting, // lost the connection; trying to get back to the same character
        Refused,      // the server turned us away (e.g. the game needs updating); not retrying
    };

    struct Settings {
        std::string host = "127.0.0.1";
        std::uint16_t port = net::kDefaultPort;
        std::uint64_t worldHash = 0;
        std::string name;
        std::uint8_t appearance = 0;
        std::string ticket;            // from the login server; empty to join as a guest (developer servers)
        KnownServers* known = nullptr; // where server keys are remembered, if anywhere
    };

    // A character the server has told us about.
    struct Remote {
        std::string name;
        std::uint8_t appearance = 0;
        game::Role role = game::Role::Player;
        net::SnapshotBuffer snapshots;
    };

    // What happened since the last Poll that the game should react to.
    struct Events {
        std::optional<net::Welcome> welcome;         // we're in (or back in)
        std::optional<net::PlayerState> playerState; // the newest word on where the server has us
        std::vector<std::string> notices;            // things to tell the player
        bool lostConnection = false;
        std::optional<game::Character> progress;     // the newest word on our character
        game::Events gameEvents;                     // what happened, oldest first
        std::optional<std::vector<std::uint32_t>> felledTrees; // which trees are down (on joining)
        std::optional<net::Creatures> creatures;              // the newest report on the creatures and our health
        std::optional<std::vector<std::uint32_t>> openGates;   // which gates are open (on joining, and when one moves)
        std::vector<net::ChatLine> chat;                       // lines for the chat box, oldest first
        std::optional<net::ReportList> reports;                // staff: the newest reports
        std::optional<std::vector<game::GroundItem>> ground;   // what we've dropped that's still lying about
        std::vector<net::LootContents> loot;                   // what's on corpses we're looting, oldest first
    };

    ~NetSession();

    // Starts connecting. `spawn` is where we'd like to start (only developer servers honour it).
    void Start(const Settings& settings);
    void StartOffline() { Shutdown(); m_status = Status::Offline; }
    // Says goodbye to the server (so it removes our character now) and disconnects.
    void Shutdown();

    // Reads everything the server sent. `localTime` is a steady clock in seconds; `spawn` is sent if we have to rejoin.
    Events Poll(double localTime, std::optional<glm::vec2> spawn);
    // Sends our unconfirmed movement commands (newest last). Throttled to a steady rate; call every frame.
    void SendMovement(double localTime, const std::deque<net::MoveCommand>& pending);

    // Requests; the server answers with GameEvents (and Progress).
    void FinishTalk(const std::string& npc);
    void StartChop(std::uint32_t tree);
    void StopChop();
    void StartSmelt();
    void StopSmelt();
    void StartFish();
    void StopFish();
    void StartCook();
    void StopCook();
    void Examine(const std::string& id);
    void UseGate(std::uint8_t gate, bool open);
    void Attack(std::uint32_t creature);
    void StopAttack();
    void CastSpell(std::uint8_t spell, std::uint32_t target);
    void Say(const std::string& text);
    void AbandonQuest(const std::string& quest);
    void OpenedReports();
    void SubmitReport(const net::SubmitReport& report);
    void RequestReports();
    void UpdateReport(const net::UpdateReport& update);
    void Equip(int bagSlot);
    void Unequip(EquipSlot slot);
    void TakeTool(ToolKind kind);
    void BankDeposit(int bagSlot, int count, int tab);
    void BankDepositAll(int tab);
    void BankWithdraw(int slot, int count);
    void BankMove(int from, int to);
    void Drop(int bagSlot);
    void Eat(int bagSlot);
    void OpenLoot(std::uint32_t creature);
    void TakeLoot(std::uint32_t creature, int index); // index -1: everything
    void PickUp(std::uint32_t id);
    void SendDevSetup(const game::DevSetup& setup);

    Status GetStatus() const { return m_status; }
    bool PlayingOffline() const { return m_status == Status::Offline; }
    bool CanPlay() const { return PlayingOffline() || Joined(); }
    bool Joined() const { return m_status == Status::Joined; }
    std::uint32_t PlayerId() const { return m_playerId; }
    std::uint32_t PingMs() const { return m_client.RoundTripMs(); }
    const std::string& Host() const { return m_settings.host; }
    const std::string& RefusedReason() const { return m_refusedReason; }

    const std::map<std::uint32_t, Remote>& Remotes() const { return m_remotes; }
    // The moment (server seconds) other characters should be drawn at now.
    const weather::Forecast& Forecast() const { return m_weather; }
    double WeatherTime(double localTime) const { return m_clock.Now(localTime); }
    // The world's clock (WorldClock.h) by the server's reckoning, once it has told us.
    std::optional<double> WorldClock(double localTime) const
    {
        if (!m_worldClockAhead) return std::nullopt;
        return m_clock.Now(localTime) + *m_worldClockAhead;
    }
    double RenderTime(double localTime) const { return m_clock.Now(localTime) - net::kInterpolationDelay; }

    static constexpr double kRetrySeconds = 3.0;
    static constexpr double kSendInterval = 1.0 / 30.0;

private:
    void Connect(double localTime);
    void SendHello(std::optional<glm::vec2> spawn);
    void HandleMessage(const std::vector<std::uint8_t>& data, double localTime, Events& events);

    Settings m_settings;
    net::NetClient m_client;
    Status m_status = Status::Idle;
    std::optional<net::Welcome> m_pendingWelcome;
    bool m_everJoined = false;
    bool m_attempting = false;
    bool m_toldUnreachable = false;
    double m_nextAttempt = 0.0;
    double m_lastPoll = 0.0;
    double m_lastSend = -1.0;
    std::uint32_t m_playerId = 0;
    std::uint64_t m_resumeToken = 0;
    std::string m_refusedReason;
    std::map<std::uint32_t, Remote> m_remotes;
    net::ServerClock m_clock;
    weather::Forecast m_weather;
    std::optional<double> m_worldClockAhead; // of the server's own running time
    double m_tickSeconds = 1.0 / net::kTickRate;
    std::vector<net::NetEvent> m_events;
};

} // namespace mv
