#pragma once

// Watches one player's connection for things the real game never does. The world already refuses every cheat it's
// asked for (it decides positions, hits, loot and money itself); this decides what to do about someone who keeps asking.
//
// Each offence adds points and points fade with time, so a one-off caused by lag comes to nothing. Enough points tells
// the staff, and more removes the player. Times are seconds on any clock that keeps up with real time.

#include "miravelle/shared/game/Events.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mv::anticheat {

enum class Offence : std::uint8_t {
    Speed,       // more seconds of movement than have really passed
    BadMovement, // a step the game would never make: too fast, too long, or not a number
    BadMessage,  // a message that doesn't decode, or that only servers send
    Flood,       // far more messages than playing takes
    OutOfReach,  // using something far away (the bank, a gate, an NPC)
    Forbidden,   // asking for developer or staff powers without having them
    Count
};
const char* Name(Offence offence);

inline constexpr double kFlagScore = 30.0;    // staff are told
inline constexpr double kKickScore = 60.0;    // the player is removed
inline constexpr double kFadePerSecond = 0.5; // so a full score is forgotten in two minutes

// Repeated manual input can be regular even when work fails or an accessibility device is in use.
enum class Work : std::uint8_t { Chop, Smelt, Fish, Cook, Count };

class Watch {
public:
    Watch() { m_lastAt.fill(-1000.0); }

    // A new connection (also after a drop): the clocks start again, but the score stays.
    void Connected(double now);

    // Whether to look at a message at all. False: too many lately, so ignore it.
    bool Allow(bool movement, double now);
    // New movement asked for, in seconds.
    void Moved(double claimedSeconds, double now);
    void Add(Offence offence, double now);

    // For staff to look at, never punished by itself: people can be regular, or play all day.
    void WorkAttempt(Work work, bool accepted, double now);
    void WorkUpdate(const game::Events& events, bool running);
    void InterruptWork();
    void Active(double now); // did something on purpose

    enum class Verdict { None, Flag, Kick };
    Verdict Judge(double now); // Flag comes once, until the score has faded away
    std::optional<std::string> TakeReview();

    double Score(double now) const;
    std::string Summary() const; // "speed x3, flood x1"

private:
    struct Bucket {
        double burst, perSecond;
        double tokens = burst;
        double at = 0.0;
        bool Take(double now);
    };
    struct Rhythm {
        double last = -1.0;
        std::vector<double> gaps;
        std::size_t attempts = 0, starts = 0, completed = 0, interrupted = 0;
    };

    Bucket m_movement{600.0, 60.0}; // the game sends 30 a second; the burst covers a connection that stalled
    Bucket m_actions{120.0, 20.0};
    double m_ahead = 0.0;   // seconds of movement asked for beyond the time that has passed
    double m_movedAt = 0.0;
    double m_score = 0.0;
    double m_scoredAt = 0.0;
    bool m_flagged = false;
    std::array<int, static_cast<std::size_t>(Offence::Count)> m_counts{};
    std::array<double, static_cast<std::size_t>(Offence::Count)> m_lastAt;
    std::array<Rhythm, static_cast<std::size_t>(Work::Count)> m_rhythms;
    double m_activeSince = -1.0;
    double m_activeAt = 0.0;
    bool m_rhythmReported = false, m_marathonReported = false;
    std::optional<Work> m_work;
    std::size_t m_breaks = 0;
    std::string m_rhythmReview;
    bool m_marathonPending = false;
};

} // namespace mv::anticheat
