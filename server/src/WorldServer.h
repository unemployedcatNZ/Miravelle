#pragma once

#include <atomic>
#include <cstdint>

namespace mv {

struct ServerConfig {
    int tickRate = 20; // simulation updates per second
};

// The authoritative world server. It owns the true state of the world;
// clients only send requests and display what the server tells them.
class WorldServer {
public:
    explicit WorldServer(const ServerConfig& config);

    // Runs the fixed-rate simulation loop until Stop() is called.
    void Run();

    // Safe to call from a signal handler or another thread.
    void Stop() { m_running.store(false); }

private:
    void Tick(double deltaSeconds);

    ServerConfig m_config;
    std::atomic<bool> m_running{false};
    std::uint64_t m_tickCount = 0;
};

} // namespace mv
