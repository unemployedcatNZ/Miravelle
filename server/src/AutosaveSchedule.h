#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace mv {

// Each slot is one recurring world tick. Reservations survive reconnects and
// do not depend on when the database finishes the previous save.
class AutosaveSchedule {
public:
    AutosaveSchedule(double seconds, int tickRate)
        : m_load(static_cast<std::size_t>(std::max(1.0, seconds * tickRate)))
    {
    }

    std::uint64_t Reserve(std::uint64_t now)
    {
        // Start successive searches a golden-ratio fraction of a period apart
        // so even a small group spreads out. Prefer unused ticks after churn.
        m_phase += 2654435769u;
        const auto start = (std::uint64_t{m_phase} * Period()) >> 32;
        auto best = start;
        for (std::size_t i = 1; i < Period() && m_load[best]; ++i) {
            const auto slot = (start + i) % Period();
            if (m_load[slot] < m_load[best]) best = slot;
        }
        ++m_load[best];
        const auto current = now % Period();
        return now + (best > current ? best - current : Period() - current + best);
    }

    void Release(std::uint64_t deadline) { --m_load[deadline % Period()]; }
    std::size_t Period() const { return m_load.size(); }

private:
    std::vector<std::size_t> m_load;
    std::uint32_t m_phase = 0;
};

} // namespace mv
