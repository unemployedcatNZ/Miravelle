#pragma once

#include "miravelle/shared/net/Protocol.h"

#include <deque>

namespace mv::net {

// Other characters arrive as a few snapshots a second. To move smoothly they're drawn slightly in the past,
// sliding between the two snapshots either side of that moment.
class SnapshotBuffer {
public:
    void Push(double serverTime, const EntityState& state);

    // The state at `time` (server seconds). Before the first snapshot: the first; past the newest: the newest.
    // Returns false if there are no snapshots yet.
    bool Sample(double time, EntityState& out) const;

    bool Empty() const { return m_samples.empty(); }
    double NewestTime() const { return m_samples.empty() ? 0.0 : m_samples.back().time; }

    static constexpr std::size_t kCapacity = 32;

private:
    struct Stamped {
        double time;
        EntityState state;
    };
    std::deque<Stamped> m_samples;
};

// How far behind the server's newest snapshot other characters are drawn: a little over two ticks,
// so one lost packet doesn't make them stop.
inline constexpr double kInterpolationDelay = 2.5 / kTickRate;

// Tracks the server's clock from the snapshots it sends, smoothing out network jitter.
class ServerClock {
public:
    // A snapshot stamped with this server time arrived at this local time.
    void Observe(double serverTime, double localTime);
    double Now(double localTime) const { return localTime + m_offset; }
    bool Synced() const { return m_synced; }
    void Reset() { m_synced = false; }

private:
    double m_offset = 0.0;
    bool m_synced = false;
};

} // namespace mv::net
