#include "ServerSettings.h"
#include "Store.h"
#include "WorldServer.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>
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

struct Options {
    mv::ServerConfig config;
    std::string worldFile = "assets/world/velthymyr.collision";
    bool useDatabase = true;
};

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

Options ParseOptions(int argc, char* argv[])
{
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--port" && i + 1 < argc) {
            options.config.port = static_cast<std::uint16_t>(std::atoi(argv[++i]));
        } else if (arg == "--max-players" && i + 1 < argc) {
            options.config.maxPlayers = static_cast<std::size_t>(std::max(1, std::atoi(argv[++i])));
        } else if (arg == "--world" && i + 1 < argc) {
            options.worldFile = argv[++i];
        } else if (arg == "--dev") {
            options.config.allowSpawnRequests = true;
            options.config.allowGuests = true;
        } else if (arg == "--no-database") {
            options.useDatabase = false;
        } else {
            MV_WARN("Unknown argument '{}'", arg);
        }
    }
    return options;
}

// The island's solid shapes, exported by the client (Miravelle.exe --export-collision). Looked for in the
// working folder, then beside the server program.
std::unique_ptr<mv::CollisionWorld> LoadWorld(const std::string& file, const char* argv0)
{
    namespace fs = std::filesystem;
    fs::path path = file;
    if (!fs::exists(path) && path.is_relative()) {
        path = fs::absolute(argv0).parent_path() / file;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Couldn't open the world file " + path.string());
    }
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    using namespace mv::tutorial;
    auto world = std::make_unique<mv::CollisionWorld>(TerrainHeight, kWorldMin, kWorldMax);
    if (!world->LoadShapes(bytes)) {
        throw std::runtime_error("The world file " + path.string() + " is damaged or not a world file");
    }
    MV_INFO("Loaded {} ({} shapes)", path.string(), world->ShapeCount());
    return world;
}

// Where the trees are: beside the world file, with the extension .trees.
std::vector<mv::game::TreeInfo> LoadTrees(const std::string& worldFile, const char* argv0)
{
    namespace fs = std::filesystem;
    fs::path path = fs::path(worldFile).replace_extension(".trees");
    if (!fs::exists(path) && path.is_relative()) {
        path = fs::absolute(argv0).parent_path() / path;
    }
    std::ifstream in(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<mv::game::TreeInfo> trees;
    if (!in.is_open() || !mv::game::LoadTrees(bytes, trees)) {
        throw std::runtime_error("Couldn't load the trees from " + path.string());
    }
    MV_INFO("Loaded {} ({} trees)", path.string(), trees.size());
    return trees;
}

} // namespace

int main(int argc, char* argv[])
{
    mv::log::Init("server");
    MV_INFO("{} world server v{}", mv::kGameName, mv::kVersion);

    int exitCode = 0;
    try {
        Options options = ParseOptions(argc, argv);
        mv::ServerSettings settings;
        options.config.identity = LoadIdentity(settings, "world_key");
        if (options.useDatabase) {
            const auto connection = settings.Get("database");
            if (!connection) {
                throw std::runtime_error("No 'database' setting in " + settings.Path().string() + " (or run with --no-database)");
            }
            mv::Database db(*connection);
            if (!db.EnsureConnected() || !mv::store::Migrate(db)) {
                throw std::runtime_error("Couldn't reach or set up the database");
            }
            options.config.databaseConnection = *connection;
            options.config.journalRoot = mv::ServerSettings::DefaultPath().parent_path() / "pending-saves";
        } else if (!options.config.allowGuests) {
            throw std::runtime_error("Without a database nobody could log in; use --dev for guests");
        }
        if (options.config.allowGuests) {
            MV_INFO("Guests may join without logging in (they aren't saved)");
        }
        mv::net::WorldRules rules;
        rules.spawn = mv::tutorial::SpawnPoint();
        rules.killHeight = mv::tutorial::kSeaLevel + 1.0f;
        if (options.config.allowSpawnRequests) {
            MV_INFO("Developer mode: clients may choose where they start");
        }

        // Quests and what NPCs say, from data files. Any problem stops the server, so it's fixed before players see it.
        {
            namespace fs = std::filesystem;
            fs::path dir = "assets/data";
            if (!fs::exists(dir)) dir = fs::absolute(argv[0]).parent_path() / "assets/data";
            if (options.config.allowSpawnRequests && fs::is_directory(fs::path(MIRAVELLE_SOURCE_DATA) / "quests")) dir = MIRAVELLE_SOURCE_DATA;
            std::vector<std::string> errors;
            if (!mv::game::LoadContent(dir, errors)) {
                for (const std::string& e : errors) MV_ERROR("  {}", e);
                throw std::runtime_error("The quest files in " + dir.string() + " have problems (listed above)");
            }
            MV_INFO("Loaded {} quests from {}", mv::game::GetContent().quests.size(), dir.string());
            if (options.config.allowSpawnRequests) options.config.watchContent = dir.string();
        }

        auto world = LoadWorld(options.worldFile, argv[0]);
        auto server = std::make_unique<mv::WorldServer>(options.config, std::move(world), rules, LoadTrees(options.worldFile, argv[0]));
        if (!server->Start()) {
            throw std::runtime_error("Couldn't start listening for players");
        }
        g_server.store(server.get());
        InstallStopHandlers();

        server->Run();
        g_server.store(nullptr);
        server.reset();
    } catch (const std::exception& e) {
        MV_FATAL("Fatal error: {}", e.what());
        exitCode = 1;
    }

    MV_INFO("Goodbye");
    mv::log::Shutdown();
    g_shutdownComplete.store(true);
    return exitCode;
}
