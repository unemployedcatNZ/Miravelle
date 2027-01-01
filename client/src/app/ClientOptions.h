#pragma once

#include "miravelle/shared/net/protocol/Common.h"
#include "miravelle/shared/world/Weather.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace mv {

// How to start the game, from the command line (see main.cpp).
struct ClientOptions {
    bool profileClient = false;
    int benchmarkSeconds = 0;
    bool benchmarkTransition = false;
    bool benchmarkLogout = false;
    // Developer option: --camera x y z lookX lookY lookZ (starts in fly mode at that spot)
    std::optional<glm::vec3> cameraPosition;
    std::optional<glm::vec3> cameraLookAt;
    // Developer option: --spawn x z (starts the player at that spot)
    std::optional<glm::vec2> spawn;
    // Developer option: --time h (holds the time of day at that hour, 0 to 24)
    std::optional<float> timeOfDay;
    // Developer option: --moveto x z (walks there on start, as if clicked)
    std::optional<glm::vec2> moveTo;
    // Developer option: --waypoint x z (marks a waypoint there on start)
    std::optional<glm::vec2> waypoint;
    // Developer option: --map (opens the world map on start)
    bool openMap = false;
    // Offline preview only. Multiplayer always uses the world forecast.
    std::optional<weather::Kind> weather;
    // Developer option: --talk (walks to Kyron and talks to him on start)
    bool talk = false;
    // Developer option: --quest <id> <active|complete> (starts the game with a quest at that stage)
    std::vector<std::pair<std::string, std::string>> questStage;
    // Developer options: --questlog (opens the Quest Log on start), --questhint (shows the Quest Log tip)
    bool openQuestLog = false;
    bool questHint = false;
    // Developer option: --settings (opens the Settings window on start)
    bool openSettings = false;
    // Developer option: --xp <amount> (starts the character with this much experience)
    long long startXp = 0;
    // Developer options: --item <id> <count> (puts items in the bag), --bag, --skills (open those panels on start)
    std::vector<std::pair<std::string, int>> items;
    bool openBag = false;
    bool bagMenu = false; // and right-click the first item (to see the menu)
    bool dropFirst = false; // drop whatever's in the first bag slot
    bool depositFirst = false; // once the bank opens, put the first thing in the bag in it
    bool openSkills = false;
    bool openCharacter = false; // --character
    // Developer option: --chop (walks to the nearest tree in the grove and starts chopping)
    bool chop = false;
    bool fight = false; // attack the nearest creature
    int castSlot = 0;   // --cast <1 or 2>: use the skill in this slot whenever it's ready (after --fight)
    bool loot = false;  // loot the first corpse we may (after --fight)
    std::string selectNpc; // select this NPC (by id), as a left click would
    std::string talkTo;    // --talk-to <npc id>: walk up to them and talk on start
    std::string ask;       // --ask "<question>": then ask them this (a question button's text)
    bool openReport = false; // --report: open the report window on start
    bool editHud = false;
    bool openLogoutMenu = false; // --logout-menu: open the power button's menu on start
    bool sampleCharacters = false; // --sample-characters: show the character list with made-up characters (no login)
    bool openStaff = false;  // --staff: open the staff Reports window on start (offline: as an Admin, with made-up reports)
    std::string say;       // say this in chat as soon as we can (once chat is open, and joined if online)
    std::string shotPath;  // save a screenshot (PNG) here after shotSeconds, then quit
    float shotSeconds = 0.0f;
    bool gate = false; // walk to the nearest gate and open it

    // The world server to join: --server host[:port]. --offline plays without one.
    std::string serverHost = "127.0.0.1";
    std::uint16_t serverPort = net::kDefaultPort;
    bool offline = false;
    bool packageSmoke = false; // Render offline with default settings, independent of the tester's profile.
    // The login server: --login-server host[:port].
    std::string loginHost = "127.0.0.1";
    std::uint16_t loginPort = net::kDefaultLoginPort;
    // Developer options: --login <email> <password> (logs in on start), --play <name> (then enters the world as
    // that character), --guest (skips logging in; only --dev world servers let guests in).
    std::string loginEmail, loginPassword, playName;
    bool guest = false;
    // --name <name>: a guest's name
    std::string name;
    // Developer option: --export-collision <file> (writes the island's solid shapes for the server, then quits)
    std::string exportCollision;
};

} // namespace mv
