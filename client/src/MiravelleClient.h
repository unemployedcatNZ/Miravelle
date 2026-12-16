#pragma once

#include "player/CharacterModel.h"
#include "player/ClickMarker.h"
#include "player/WaypointMarker.h"
#include "npc/Npc.h"
#include "miravelle/shared/game/Content.h"
#include "miravelle/shared/game/Game.h"
#include "ui/DialogueBox.h"
#include "ui/MenuBar.h"
#include "ui/QuestJournal.h"
#include "ui/SettingsWindow.h"
#include "ui/BagWindow.h"
#include "ui/SkillsWindow.h"
#include "ui/CharacterWindow.h"
#include "world/ChoppableTree.h"
#include "world/GateModel.h"
#include "world/Pigs.h"
#include "settings/GameSettings.h"
#include "miravelle/shared/progression/Experience.h"
#include "world/TutorialCastle.h"
#include "net/NetSession.h"
#include "net/LoginSession.h"
#include "net/KnownServers.h"
#include "ui/AccountScreen.h"
#include "miravelle/shared/net/Movement.h"

#include "miravelle/engine/Application.h"
#include "miravelle/engine/FlyCamera.h"
#include "miravelle/engine/OrbitCamera.h"
#include "miravelle/engine/render/Renderer.h"
#include "miravelle/engine/render/RenderTarget.h"
#include "miravelle/engine/ui/Canvas.h"
#include "miravelle/engine/ui/Minimap.h"
#include "miravelle/engine/ui/WorldMap.h"
#include "miravelle/shared/world/CharacterMotor.h"
#include "miravelle/shared/world/Pathfinder.h"

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>

namespace mv {

struct ClientOptions {
    // Developer option: --camera x y z lookX lookY lookZ (starts in fly mode at that spot)
    std::optional<glm::vec3> cameraPosition;
    std::optional<glm::vec3> cameraLookAt;
    // Developer option: --spawn x z (starts the player at that spot)
    std::optional<glm::vec2> spawn;
    // Developer option: --moveto x z (walks there on start, as if clicked)
    std::optional<glm::vec2> moveTo;
    // Developer option: --waypoint x z (marks a waypoint there on start)
    std::optional<glm::vec2> waypoint;
    // Developer option: --map (opens the world map on start)
    bool openMap = false;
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
    bool openSkills = false;
    bool openCharacter = false; // --character
    // Developer option: --chop (walks to the nearest tree in the grove and starts chopping)
    bool chop = false;
    bool gate = false; // walk to the nearest gate and open it

    // The world server to join: --server host[:port]. --offline plays without one.
    std::string serverHost = "127.0.0.1";
    std::uint16_t serverPort = net::kDefaultPort;
    bool offline = false;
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

// The Miravelle game client.
//
// Controls: left click (or hold) on the ground to walk there (routes around obstacles); hold the right mouse button and
// drag to turn the camera; mouse wheel to zoom; Space to jump; Shift to walk; Esc to stop.
class MiravelleClient final : public Application {
public:
    explicit MiravelleClient(const ClientOptions& options = {});
    ~MiravelleClient() override;

protected:
    void OnStart() override;
    void OnEvent(const SDL_Event& event) override;
    void OnUpdate(float deltaSeconds) override;
    void OnRender() override;
    void OnShutdown() override;

private:
    enum class CameraMode { Player, Fly };

    void UpdatePlayer(float deltaSeconds);
    void UpdateFlyCamera(float deltaSeconds);
    void Respawn();
    void FaceSpawn(); // turns the character and camera as at the start, and forgets any route
    void UpdateTitle(float deltaSeconds);
    void ToggleWorldMap();
    void UpdateWaypoint();
    void DrawWaypointHud(int screenWidth);

    // Click-to-move: picks the ground (or minimap) under the cursor and sets the destination.
    // Returns true if a destination was set.
    bool MoveToCursor(bool showMarker);
    void SetDestination(const glm::vec3& point, bool showMarker);
    void PlanRoute();
    std::optional<glm::vec3> PickWorld(glm::vec2 pixel) const;
    void PixelRay(glm::vec2 pixel, glm::vec3& origin, glm::vec3& direction) const;

    // NPCs: clicking one walks over to them, then they talk.
    void SpawnNpcs();
    int PickNpc(glm::vec2 pixel) const; // index into m_npcs, or -1
    void TalkTo(int npc);
    void StartConversation(int npc);
    void UpdateNpcs(float deltaSeconds);
    void DrawNpcLabels(int screenWidth, int screenHeight);
    // Called once the player has read a conversation to the end: the server (or, offline, the client) decides what follows.
    void FinishConversation(const Npc& npc);
    void DrawQuestHud(int screenWidth, int screenHeight);
    // Big announcements across the upper middle of the screen, one after another.
    void ShowBanner(std::string heading, std::string title, std::string detail = {});
    void DrawExperienceBar(int screenWidth, int screenHeight);
    void DrawQuestLogHint(int screenWidth, int screenHeight);
    void ToggleQuestJournal();
    void ToggleSettings();
    void ApplySettings();

    // Items, skills and gathering (MiravelleClientGathering.cpp).
    void SpawnTrees();
    int PickTree(glm::vec2 pixel) const; // index into m_trees, or -1
    void GoChop(int tree);
    // Gates: clicking one walks over and opens or closes it.
    int PickGate(glm::vec2 pixel) const; // index into m_gateModels, or -1
    void GoUseGate(int gate);
    void UseGate(int gate);
    void SetGates(const std::vector<std::uint32_t>& open, bool snap);
    void UpdateGates(float deltaSeconds);
    void StartChopping(int tree);
    void StopChopping(bool tellServer = true); // false: the rules already stopped us
    void UpdateGathering(float deltaSeconds);
    // Shows what the game rules say happened: messages, banners, rewards, trees falling.
    void ApplyGameEvents(const game::Events& events);
    // Offline only: runs the rules here, as the server would.
    bool PlayingOffline() const { return !m_net.Joined(); }
    void ToggleBag();
    void ToggleSkills();
    void ToggleCharacter();
    // Equipping: run here offline, asked of the server online.
    void EquipFromBag(int bagSlot);
    void UnequipSlot(EquipSlot slot);
    bool HandleSidePanelEvent(const SDL_Event& event); // true if the Bag or Skills used it
    void DrawSidePanels(int screenWidth, int screenHeight);
    // Draws the character, turned as the player wants, into m_portrait for the Character window.
    void RenderPortrait();
    // Draws the face of whoever we're talking to into m_dialoguePortrait for the dialogue box.
    void RenderDialoguePortrait();
    // A line of text in the message feed above the XP bar ("You get some logs.").
    void ShowMessage(std::string text, glm::vec4 color = {0.95f, 0.92f, 0.82f, 1.0f});
    void DrawMessages(int screenWidth, int screenHeight);
    glm::vec2 CursorPixels() const;

    // Online play (MiravelleClientNetwork.cpp).
    void StartNetwork();
    void UpdateNetwork(float deltaSeconds);
    void MovePlayer(const MoveInput& input, float deltaSeconds); // predicted when online
    void UpdateRemoteCharacters(float deltaSeconds);
    void AppendRemoteDrawItems(std::vector<DrawItem>& items) const;
    void DrawRemoteLabels(int screenWidth, int screenHeight);
    void DrawConnectionStatus(int screenWidth, int screenHeight);
    bool ExportCollision(const std::string& path) const;
    // The screens before the world: logging in and choosing a character.
    void ShowAccountScreens(std::string message = {}, bool problem = false);
    void UpdateAccountScreens(float deltaSeconds);
    void SetPlayerLook(const game::Appearance& look);
    glm::vec3 PlayerDrawPosition() const { return m_player.position + m_drawOffset; }
    static double LocalClock();

    ClientOptions m_options;
    std::unique_ptr<Renderer> m_renderer;
    std::unique_ptr<TutorialCastleScene> m_scene;
    std::unique_ptr<Minimap> m_minimap;
    std::unique_ptr<Canvas> m_canvas;
    std::unique_ptr<WorldMap> m_worldMap;
    std::unique_ptr<Font> m_hudFont; // small text beside the minimap
    std::unique_ptr<DialogueBox> m_dialogue;

    std::vector<Npc> m_npcs;
    game::Gates m_gates;                 // their solid shapes, and which are open
    std::vector<GateModel> m_gateModels; // how they look
    bool m_gatesSynced = false;          // heard from the server once (later changes swing rather than jump)
    int m_gateTarget = -1;               // walking over to open or close this gate
    std::unique_ptr<PigHerd> m_pigs; // pottering about in the pen north of the village
    int m_talkTarget = -1; // walking over to talk to this NPC
    int m_talkingTo = -1;  // in conversation with this NPC
    // Just finished talking to this NPC: if they now have another quest for us, carry straight on.
    int m_followUpNpc = -1;
    float m_followUpUntil = 0.0f;
    std::unique_ptr<game::ContentWatcher> m_contentWatcher;
    float m_lastContentCheck = 0.0f;
    void ReloadContentIfChanged();
    game::Character m_character = game::NewCharacter(); // XP, bag, skills and quests, as the server has them
    std::unique_ptr<Font> m_bannerFont, m_bannerTitleFont;
    struct Banner {
        std::string heading; // "Quest complete"
        std::string title;   // "Report for Duty"
        std::string detail;  // "+100 XP"
    };
    std::deque<Banner> m_banners; // the first is showing
    float m_bannerTime = 0.0f;    // seconds the first has been showing
    float m_xpBarShown = 0.0f;    // the bar's fill, easing toward the real value
    std::unique_ptr<QuestJournal> m_journal;
    std::unique_ptr<Font> m_keyFont, m_hintTitleFont, m_hintFont;
    std::unique_ptr<MenuBar> m_menuBar;
    std::unique_ptr<SettingsWindow> m_settingsWindow;
    GameSettings m_settings;
    std::string m_settingsPath;
    float m_questLogHintTime = -1.0f; // "Use [Q] to open the Quest Log", shown once after the first quest; negative when hidden
    bool m_questLogHintShown = false;

    std::unique_ptr<BagWindow> m_bagWindow;
    std::unique_ptr<SkillsWindow> m_skillsWindow;
    std::unique_ptr<CharacterWindow> m_characterWindow;
    RenderTarget m_portrait;                     // the character, as shown in the Character window
    RenderTarget m_dialoguePortrait;             // the face of whoever we're talking to
    std::optional<CharacterModel> m_portraitModel;
    std::uint8_t m_portraitLook = 0xFF;
    std::string m_characterName; // as the server has it (or --name offline)
    game::Role m_characterRole = game::Role::Player;
    std::vector<ChoppableTree> m_trees;
    int m_chopTarget = -1;   // walking over to chop this tree
    int m_choppingTree = -1; // chopping this tree now
    game::TreeField m_treeField; // which trees are standing (the server's word when online)
    game::Chopping m_chop;       // offline: the chopping rules, run here
    std::mt19937 m_random{std::random_device{}()};
    game::DevSetup m_devSetup;   // developer options, applied here and sent to --dev servers
    struct Message {
        std::string text;
        glm::vec4 color;
        float time; // when it was shown
    };
    std::deque<Message> m_messages;

    CameraMode m_mode = CameraMode::Player;
    FlyCamera m_flyCamera;
    OrbitCamera m_orbitCamera;
    glm::mat4 m_lastViewProj{1.0f};

    CharacterState m_player;
    MotorSettings m_motor;
    CharacterModel m_playerModel;
    ClickMarker m_clickMarker;
    WaypointMarker m_waypointMarker;
    bool m_snappingNorth = false;   // camera turning to face north after clicking the minimap notch
    float m_playerYaw = 0.0f; // radians, 0 faces +Z
    bool m_jumpQueued = false;

    std::unique_ptr<Pathfinder> m_pathfinder;
    std::optional<glm::vec3> m_destination; // where the player asked to go
    std::deque<glm::vec3> m_route;          // waypoints still to walk, ending at (or near) the destination
    glm::vec3 m_plannedFor{0.0f};           // destination the current route was planned for
    float m_replanTimer = 0.0f;
    int m_replans = 0;                      // times the route was re-planned after getting stuck
    bool m_routeReachesGoal = true;         // false: the route ends partway (a long trip); plan on from there
    float m_planDistance = 0.0f;            // distance to the destination when the route was planned
    bool m_holdingMove = false;     // left button held on the world: keep steering to the cursor
    float m_holdTimer = 0.0f;       // time since the marker was last refreshed while holding
    float m_stuckTimer = 0.0f;
    glm::vec2 m_stuckCheckPosition{0.0f};

    NetSession m_net;
    net::Predictor m_predictor;
    net::WorldRules m_rules;
    std::uint64_t m_worldHash = 0;
    glm::vec3 m_drawOffset{0.0f}; // eases away the difference when the server corrects our position
    struct RemoteCharacter {
        std::string name;
        game::Role role = game::Role::Player;
        std::optional<CharacterModel> model;
        net::EntityState shown;
    };
    std::map<std::uint32_t, RemoteCharacter> m_remoteCharacters; // other players near us

    bool m_inAccountScreens = false; // logging in or choosing a character, before the world
    std::unique_ptr<AccountScreen> m_accountScreen;
    LoginSession m_login;
    KnownServers m_knownServers;
    std::uint8_t m_shownLook = 0xFF; // the look m_playerModel was built with
    bool m_autoPlayed = false;       // --play was acted on

    float m_time = 0.0f;
    float m_titleTimer = 0.0f;
    int m_framesSinceTitle = 0;
};

} // namespace mv
