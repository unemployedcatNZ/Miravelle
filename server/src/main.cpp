#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

#include <atomic>
#include <chrono>
#include <exception>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

namespace {

std::atomic<mv::WorldServer*> g_server{nullptr};
std::atomic<bool> g_shutdownComplete{false};

void RequestStop()
{
    if (mv::WorldServer* server = g_server.load()) {
        server->Stop();
    }
}

#ifdef _WIN32
// Called by Windows on its own thread for Ctrl+C, Ctrl+Break, closing the console, logoff and shutdown.
BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType)
{
    RequestStop();
    if (ctrlType == CTRL_CLOSE_EVENT || ctrlType == CTRL_LOGOFF_EVENT || ctrlType == CTRL_SHUTDOWN_EVENT) {
        // Windows kills the process as soon as this returns, so give main() time to save and exit cleanly.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
        while (!g_shutdownComplete.load() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
    return TRUE;
}

void InstallStopHandlers()
{
    SetConsoleCtrlHandler(nullptr, FALSE); // make sure Ctrl+C isn't ignored (it can be inherited as disabled)
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
}
#else
extern "C" void HandleStopSignal(int /*signal*/) { RequestStop(); }

void InstallStopHandlers()
{
    std::signal(SIGINT, HandleStopSignal);
    std::signal(SIGTERM, HandleStopSignal);
}
#endif

} // namespace

int main()
{
    mv::log::Init("server");
    MV_INFO("{} world server v{}", mv::kGameName, mv::kVersion);

    int exitCode = 0;
    try {
        mv::WorldServer server(mv::ServerConfig{});
        g_server.store(&server);
        InstallStopHandlers();

        server.Run();
        g_server.store(nullptr);
    } catch (const std::exception& e) {
        MV_FATAL("Fatal error: {}", e.what());
        exitCode = 1;
    }

    MV_INFO("Goodbye");
    mv::log::Shutdown();
    g_shutdownComplete.store(true);
    return exitCode;
}
