#include "LoginServer.h"
#include "ServerSettings.h"
#include "Store.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/Version.h"

#include <atomic>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

namespace {

std::atomic<mv::LoginServer*> g_server{nullptr};

#ifdef _WIN32
BOOL WINAPI ConsoleCtrlHandler(DWORD)
{
    if (mv::LoginServer* s = g_server.load()) s->Stop();
    Sleep(2000);
    return TRUE;
}
#else
extern "C" void HandleStopSignal(int)
{
    if (mv::LoginServer* s = g_server.load()) s->Stop();
}
#endif

// The server's identity key lives in server.ini; made the first time so it stays the same from run to run.
mv::net::ServerIdentity LoadIdentity(mv::ServerSettings& settings, const std::string& name)
{
    if (auto hex = settings.Get(name)) {
        if (auto identity = mv::net::ServerIdentity::FromSecretHex(*hex)) return *identity;
        throw std::runtime_error(name + " in " + settings.Path().string() + " isn't a valid key");
    }
    const auto identity = mv::net::ServerIdentity::Generate();
    if (!settings.Set(name, identity.SecretHex())) {
        throw std::runtime_error("Couldn't save a new " + name + " to " + settings.Path().string());
    }
    MV_INFO("Made a new identity key ({} in {})", name, settings.Path().string());
    return identity;
}

} // namespace

int main(int argc, char* argv[])
{
    mv::log::Init("login");
    MV_INFO("{} login server v{}", mv::kGameName, mv::kVersion);
    int exitCode = 0;
    try {
        mv::LoginConfig config;
        std::string roleName, roleEmail;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            if (arg == "--set-role" && i + 2 < argc) {
                roleEmail = argv[++i];
                roleName = argv[++i];
            } else if (arg == "--port" && i + 1 < argc) config.port = static_cast<std::uint16_t>(std::atoi(argv[++i]));
            else if (arg == "--world-host" && i + 1 < argc) config.worldHost = argv[++i];
            else if (arg == "--world-port" && i + 1 < argc) config.worldPort = static_cast<std::uint16_t>(std::atoi(argv[++i]));
            else MV_WARN("Unknown argument '{}'", arg);
        }

        // The items, so characters' gear reads back (the character list shows what each is wearing).
        {
            namespace fs = std::filesystem;
            fs::path dir = fs::absolute(argv[0]).parent_path() / "assets/data";
            if (!fs::is_directory(dir / "items")) dir = "assets/data";
            if (!fs::is_directory(dir / "items")) dir = MIRAVELLE_SOURCE_DATA;
            std::vector<std::string> errors;
            if (!mv::game::LoadContent(dir, errors)) {
                for (const std::string& e : errors) MV_ERROR("  {}", e);
                throw std::runtime_error("The data files in " + dir.string() + " have problems (listed above)");
            }
        }

        mv::ServerSettings settings;
        const auto connection = settings.Get("database");
        if (!connection) {
            throw std::runtime_error("No 'database' setting in " + settings.Path().string());
        }
        {
            mv::Database db(*connection);
            if (!db.EnsureConnected() || !mv::store::Migrate(db)) {
                throw std::runtime_error("Couldn't reach or set up the database");
            }
            // --set-role <account email> <player|mod|admin>: changes it and stops (no need to start the server).
            if (!roleEmail.empty()) {
                const auto role = mv::game::ParseRole(roleName);
                if (!role) throw std::runtime_error("Unknown position '" + roleName + "' (use player, mod or admin)");
                if (!mv::store::SetRole(db, roleEmail, *role)) throw std::runtime_error("There's no account with that email");
                MV_INFO("That account is now {}, with every character on it. It takes effect the next time they enter the world.",
                    *role == mv::game::Role::Player ? "a player" : mv::game::RoleName(*role));
                mv::log::Shutdown();
                return 0;
            }
        }
        mv::LoginServer server(config, *connection, LoadIdentity(settings, "login_key"));
        if (!server.Start()) throw std::runtime_error("Couldn't start listening");
        g_server.store(&server);
#ifdef _WIN32
        SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
#else
        std::signal(SIGINT, HandleStopSignal);
        std::signal(SIGTERM, HandleStopSignal);
#endif
        server.Run();
        g_server.store(nullptr);
    } catch (const std::exception& e) {
        MV_FATAL("Fatal error: {}", e.what());
        exitCode = 1;
    }
    MV_INFO("Goodbye");
    mv::log::Shutdown();
    return exitCode;
}
