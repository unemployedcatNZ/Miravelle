#include "WorldServer.h"

#include "miravelle/shared/Log.h"

#include <chrono>
#include <thread>

namespace mv {

WorldServer::WorldServer(const ServerConfig& config)
    : m_config(config)
{
}

void WorldServer::Run()
{
    using Clock = std::chrono::steady_clock;

    const auto tickInterval = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / m_config.tickRate));
    const double tickSeconds = 1.0 / m_config.tickRate;

    m_running.store(true);
    MV_INFO("World server running at {} ticks/second. Press Ctrl+C to stop.", m_config.tickRate);

    auto nextTick = Clock::now();
    while (m_running.load()) {
        Tick(tickSeconds);

        nextTick += tickInterval;
        const auto now = Clock::now();
        if (nextTick < now) {
            // We fell behind (e.g. paused in a debugger); don't try to "catch up" in a burst.
            nextTick = now;
        }
        std::this_thread::sleep_until(nextTick);
    }

    MV_INFO("World server stopped after {} ticks", m_tickCount);
}

void WorldServer::Tick(double /*deltaSeconds*/)
{
    ++m_tickCount;

    // Heartbeat every 10 seconds so we can see the server is alive.
    if (m_tickCount % (static_cast<std::uint64_t>(m_config.tickRate) * 10) == 0) {
        MV_INFO("Heartbeat: uptime {}s", m_tickCount / static_cast<std::uint64_t>(m_config.tickRate));
    }
}

} // namespace mv
