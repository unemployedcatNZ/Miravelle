#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"
#include "Diagnostics.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"
#include "miravelle/shared/net/Protocol.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // lets SDL provide the correct entry point on each platform

#include <charconv>
#include <stdexcept>
#include <cstdlib>
#include <exception>
#include <string>
#include <string_view>

namespace {

// The command line. Most of these are developer shortcuts for testing and taking screenshots without clicking through
// the game: start offline, jump to a place or a stage of a quest, open a window, fight the nearest creature, save a
// screenshot after a few seconds and quit. A player starting the game normally passes none of them. Unknown
// arguments are logged and ignored rather than stopping the game.
mv::ClientOptions ParseOptions(int argc, char* argv[])
{
    mv::ClientOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--profile-client") {
            options.profileClient = true;
        } else if (arg == "--benchmark-logout") {
            options.benchmarkLogout = true;
            options.benchmarkTransition = true;
        } else if (arg == "--benchmark-transition") {
            options.benchmarkTransition = true;
        } else if (arg == "--benchmark-seconds") {
            if (++i >= argc) throw std::invalid_argument("Missing benchmark duration");
            const std::string_view value = argv[i];
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data(), end, options.benchmarkSeconds);
            if (parsed.ec != std::errc{} || parsed.ptr != end || options.benchmarkSeconds < 1 || options.benchmarkSeconds > 600)
                throw std::invalid_argument("Benchmark duration must be 1 to 600 seconds");
            options.profileClient = true;
        } else if (arg == "--camera" && i + 6 < argc) {
            float v[6];
            for (float& value : v) {
                value = std::strtof(argv[++i], nullptr);
            }
            options.cameraPosition = glm::vec3(v[0], v[1], v[2]);
            options.cameraLookAt = glm::vec3(v[3], v[4], v[5]);
        } else if (arg == "--spawn" && i + 2 < argc) {
            const float x = std::strtof(argv[++i], nullptr);
            const float z = std::strtof(argv[++i], nullptr);
            options.spawn = glm::vec2(x, z);
        } else if (arg == "--weather" && i + 1 < argc) {
            options.weather = mv::weather::Parse(argv[++i]);
        } else if (arg == "--time" && i + 1 < argc) {
            options.timeOfDay = std::strtof(argv[++i], nullptr) / 24.0f;
        } else if (arg == "--moveto" && i + 2 < argc) {
            const float x = std::strtof(argv[++i], nullptr);
            const float z = std::strtof(argv[++i], nullptr);
            options.moveTo = glm::vec2(x, z);
        } else if (arg == "--waypoint" && i + 2 < argc) {
            const float x = std::strtof(argv[++i], nullptr);
            const float z = std::strtof(argv[++i], nullptr);
            options.waypoint = glm::vec2(x, z);
        } else if (arg == "--map") {
            options.openMap = true;
        } else if (arg == "--talk") {
            options.talk = true;
        } else if (arg == "--questlog") {
            options.openQuestLog = true;
        } else if (arg == "--xp" && i + 1 < argc) {
            options.startXp = std::strtoll(argv[++i], nullptr, 10);
        } else if (arg == "--item" && i + 2 < argc) {
            options.items.emplace_back(argv[i + 1], std::atoi(argv[i + 2]));
            i += 2;
        } else if (arg == "--shot" && i + 2 < argc) {
            options.shotPath = argv[i + 1];
            options.shotSeconds = static_cast<float>(std::atof(argv[i + 2]));
            i += 2;
        } else if (arg == "--say" && i + 1 < argc) {
            options.say = argv[++i];
        } else if (arg == "--talk-to" && i + 1 < argc) {
            options.talkTo = argv[++i];
        } else if (arg == "--ask" && i + 1 < argc) {
            options.ask = argv[++i];
        } else if (arg == "--sample-characters") {
            options.sampleCharacters = true;
        } else if (arg == "--logout-menu") {
            options.openLogoutMenu = true;
        } else if (arg == "--edit-hud") {
            options.editHud = true;
        } else if (arg == "--report") {
            options.openReport = true;
        } else if (arg == "--staff") {
            options.openStaff = true;
        } else if (arg == "--select" && i + 1 < argc) {
            options.selectNpc = argv[++i];
        } else if (arg == "--fight") {
            options.fight = true;
        } else if (arg == "--cast" && i + 1 < argc) {
            options.castSlot = std::atoi(argv[++i]);
        } else if (arg == "--loot") {
            options.loot = true;
        } else if (arg == "--gate") {
            options.gate = true;
        } else if (arg == "--chop") {
            options.chop = true;
        } else if (arg == "--bag") {
            options.openBag = true;
        } else if (arg == "--drop-first") {
            options.dropFirst = true;
        } else if (arg == "--bag-menu") {
            options.openBag = options.bagMenu = true;
        } else if (arg == "--character") {
            options.openCharacter = true;
        } else if (arg == "--skills") {
            options.openSkills = true;
        } else if (arg == "--settings") {
            options.openSettings = true;
        } else if (arg == "--questhint") {
            options.questHint = true;
        } else if (arg == "--server" && i + 1 < argc) {
            // host or host:port
            const std::string_view value = argv[++i];
            const std::size_t colon = value.rfind(':');
            if (colon != std::string_view::npos) {
                options.serverHost = std::string(value.substr(0, colon));
                options.serverPort = static_cast<std::uint16_t>(std::atoi(std::string(value.substr(colon + 1)).c_str()));
            } else {
                options.serverHost = std::string(value);
            }
        } else if (arg == "--login-server" && i + 1 < argc) {
            const std::string_view value = argv[++i];
            const std::size_t colon = value.rfind(':');
            options.loginHost = std::string(value.substr(0, colon));
            if (colon != std::string_view::npos) {
                options.loginPort = static_cast<std::uint16_t>(std::atoi(std::string(value.substr(colon + 1)).c_str()));
            }
        } else if (arg == "--login" && i + 2 < argc) {
            options.loginEmail = argv[++i];
            options.loginPassword = argv[++i];
        } else if (arg == "--play" && i + 1 < argc) {
            options.playName = argv[++i];
        } else if (arg == "--deposit-first") {
            options.depositFirst = true;
        } else if (arg == "--guest") {
            options.guest = true;
        } else if (arg == "--package-smoke" && i + 1 < argc) {
            options.packageSmoke = true;
            options.offline = true;
            options.shotPath = argv[++i];
            options.shotSeconds = 1.0f;
        } else if (arg == "--offline") {
            options.offline = true;
        } else if (arg == "--name" && i + 1 < argc) {
            options.name = argv[++i];
        } else if (arg == "--export-collision" && i + 1 < argc) {
            options.exportCollision = argv[++i];
            options.offline = true;
        } else if (arg == "--quest" && i + 2 < argc) {
            options.questStage.emplace_back(argv[i + 1], argv[i + 2]);
            i += 2;
        } else {
            MV_WARN("Unknown argument '{}'", arg);
        }
    }
    if (options.benchmarkLogout && options.benchmarkSeconds < 3)
        throw std::invalid_argument("Benchmark logout requires at least three seconds");
    if (options.benchmarkTransition && (!options.offline || options.benchmarkSeconds < 2))
        throw std::invalid_argument("Benchmark transitions require offline play and at least two seconds");
    return options;
}

} // namespace

int main(int argc, char* argv[])
{
    const auto entry = mv::profile::Clock::now();
    auto& diagnostics = mv::Diagnostics::Client();
    // Export before opening logs or initializing graphics, even if the game cannot start.
    if (argc >= 2 && std::string_view(argv[1]) == "--export-diagnostics") {
        const std::string_view session = argc == 3 ? argv[2] : "1";
        if (argc > 3 || session.size() != 1 || session[0] < '1' || session[0] > '0' + static_cast<int>(mv::Diagnostics::kSessions)) return 2;
        const auto dir = mv::Diagnostics::Directory();
        if (!diagnostics.Export(dir, static_cast<unsigned>(session[0] - '1'))) {
            std::fprintf(stderr, "Session unavailable or report could not be saved.\n");
            return 1;
        }
        std::printf("Review before sharing: %s\n", reinterpret_cast<const char*>((dir / "report.txt").u8string().c_str()));
        return 0;
    }
    mv::log::Init("client");
    MV_INFO("{} client v{} protocol {}", mv::kGameName, mv::kVersion, mv::net::kProtocolVersion);

    // Anything that escapes the game (a shader that won't compile, no usable graphics driver) ends here: it's logged and
    // shown in a message box, so the player sees why the game closed instead of it just vanishing.
    int exitCode = 0;
    bool unattended = true;
    try {
        const auto options = ParseOptions(argc, argv);
        if (options.profileClient) mv::profile::Start(entry, options.benchmarkSeconds);
        unattended = !options.exportCollision.empty() || options.packageSmoke || options.benchmarkSeconds != 0;
        if (!unattended && !diagnostics.Start(mv::Diagnostics::Directory())) MV_WARN("Client diagnostics unavailable");
        {
            mv::MiravelleClient client(options);
            exitCode = client.Run();
        }
        if (!mv::profile::Save()) {
            MV_ERROR("Cannot write client-profile.json");
            exitCode = 1;
        }
        diagnostics.Finish(exitCode == 0);
    } catch (const std::exception& e) {
        MV_FATAL("Fatal error: {}", e.what());
        diagnostics.Finish(false, e.what());
        if (!unattended) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Miravelle", e.what(), nullptr);
        exitCode = 1;
    }

    mv::log::Shutdown();
    return exitCode;
}
