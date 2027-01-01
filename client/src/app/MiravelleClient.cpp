#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "Diagnostics.h"
#include "miravelle/shared/game/StoryPhases.h"
#include "miravelle/shared/world/MainlandTerrain.h"
#include "ui/Theme.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>
#include <glad/glad.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>

// The game client itself: starting up, stepping everything on each frame, and shutting down.
namespace mv {

namespace {

// Game assets live in assets/ next to the executable (copied there by the build).
std::string AssetsDirectory()
{
    const char* base = SDL_GetBasePath();
    return std::string(base ? base : "") + "assets/";
}

std::string BaseTitle()
{
    return std::string(kGameName) + " v" + std::string(kVersion);
}

WindowConfig MakeWindowConfig()
{
    WindowConfig config;
    config.title = BaseTitle();
    config.width = 1280;
    config.height = 720;
    config.iconPath = AssetsDirectory() + "icon/miravelle.bmp";
    return config;
}

} // namespace

MiravelleClient::MiravelleClient(const ClientOptions& options)
    : Application(MakeWindowConfig())
    , m_options(options)
    , m_flyCamera(glm::vec3(0.0f, 5.0f, -80.0f), 90.0f, 0.0f)
{
}

MiravelleClient::~MiravelleClient() = default;

void MiravelleClient::OnStart()
{
    profile::Mark("window_ready");
    Diagnostics::Client().Graphics(reinterpret_cast<const char*>(glGetString(GL_VERSION)),
        reinterpret_cast<const char*>(glGetString(GL_RENDERER)), reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    if (m_options.offline) {
        m_net.StartOffline();
        if (m_options.weather) m_offlineWeather.Command(std::string(weather::Name(*m_options.weather)) + " instant", 0);
    }
    // Quests and NPC lines, from data files (the server has its own copy and decides what happens).
    {
        std::vector<std::string> errors;
        std::filesystem::path dir = AssetsDirectory() + "data";
#ifndef NDEBUG
        if (std::error_code ec; std::filesystem::is_directory(std::filesystem::path(MIRAVELLE_SOURCE_DATA) / "quests", ec)) dir = MIRAVELLE_SOURCE_DATA;
#endif
        if (game::LoadContent(dir, errors)) {
            MV_INFO("Loaded {} quests", game::GetContent().quests.size());
        } else {
            Diagnostics::Client().Record(Diagnostics::Event::ContentError);
            MV_ERROR("The quest files have problems, so there are no quests:");
            for (const std::string& e : errors) MV_ERROR("  {}", e);
        }
        m_contentWatcher = std::make_unique<game::ContentWatcher>(dir);
        m_character = game::NewCharacter();
    }
    m_renderer = std::make_unique<Renderer>();
    Diagnostics::Client().Record(Diagnostics::Event::BuildingWorld);

    profile::Mark("renderer_ready");
    const Uint64 start = SDL_GetTicks();
    profile::Span island("island_build");
    m_scene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle());
    island.Finish();
    profile::Span mainlandBuild("mainland_build");
    m_mainland = std::make_unique<TutorialCastleScene>(BuildMainland(*m_scene->collision));
    mainlandBuild.Finish();
    {
        profile::Span ground("ground_sampling");
        // The lie of the land under all the water, so the renderer can foam it where it runs shallow at a shore.
        constexpr float kStep = 2.0f;
        const glm::vec2 min = tutorial::kWorldMin, max = tutorial::kWorldMax;
        const int w = static_cast<int>((max.x - min.x) / kStep) + 1, d = static_cast<int>((max.y - min.y) / kStep) + 1;
        std::vector<float> heights(static_cast<std::size_t>(w) * static_cast<std::size_t>(d));
        for (int z = 0; z < d; ++z) {
            for (int x = 0; x < w; ++x) {
                heights[static_cast<std::size_t>(z) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] =
                    tutorial::TerrainHeight(min.x + static_cast<float>(x) * kStep, min.y + static_cast<float>(z) * kStep);
            }
        }
        ground.Finish();
        profile::Span upload("ground_upload");
        m_renderer->SetGroundHeights(heights, w, d, min, min + glm::vec2(static_cast<float>(w - 1), static_cast<float>(d - 1)) * kStep);
    }

    SpawnTrees();
    // The minimap photographs the area once from above, trees and all.
    m_minimap = std::make_unique<Minimap>();
    std::vector<DrawItem> mapItems{{&m_scene->mesh, glm::mat4(1.0f)}};
    for (const ChoppableTree& tree : m_trees) {
        tree.AppendDrawItems(mapItems);
    }
    for (const MineableRock& rock : m_rocks) {
        rock.AppendDrawItems(mapItems);
    }
    m_minimap->Capture(*m_renderer, m_scene->lighting, mapItems, glm::vec2(-tutorial::kWorldHalfSize), glm::vec2(tutorial::kWorldHalfSize));
    SpawnNpcs();
    m_gates = game::Gates(*m_scene->collision, game::TutorialGates());
    for (const game::GateDef& gate : game::TutorialGates()) m_gateModels.emplace_back(gate);
    SpawnCreatures();
    // NPCs contribute solid shapes. Export after spawning them, before settings or music.
    if (!m_options.exportCollision.empty()) {
        if (!ExportCollision(m_options.exportCollision)) throw std::runtime_error("World export failed");
        RequestQuit();
        return;
    }
    profile::Span navigation("navigation_init");
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor, glm::vec2(-tutorial::kWorldHalfSize), glm::vec2(tutorial::kWorldHalfSize));
    navigation.Finish();
    m_minimap->landmarks = m_scene->landmarks;

    // The full map (M) reuses the minimap's image of the area.
    m_canvas = std::make_unique<Canvas>();
    m_worldMap = std::make_unique<WorldMap>(AssetsDirectory());
    m_worldMap->SetImage(m_minimap->MapTexture(), m_minimap->MapViewProjection(), glm::vec2(-tutorial::kWorldHalfSize),
        glm::vec2(tutorial::kWorldHalfSize));
    m_worldMap->SetTerrain(&tutorial::TerrainHeight, tutorial::kSeaLevel);
    m_worldMap->SetLandmarks(m_scene->landmarks);
    m_worldMap->SetTitle(m_scene->mapTitle);
    m_hudFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontMedium, 14.5f);
    m_dialogue = std::make_unique<DialogueBox>(AssetsDirectory());
    m_chat = std::make_unique<ChatBox>();
    m_bannerFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontSemiBold, 14.5f);
    m_bannerTitleFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontDisplay, 36.0f);
    m_floaterFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontSemiBold, 26.0f);
    m_plateFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontSemiBold, 13.5f);
    m_journal = std::make_unique<QuestJournal>(AssetsDirectory());
    m_reportWindow = std::make_unique<ReportWindow>(AssetsDirectory());
    m_staffWindow = std::make_unique<StaffReportsWindow>(AssetsDirectory());
    m_keyFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontSemiBold, 15.0f);
    m_hintTitleFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontDisplay, 26.0f);
    m_hintFont = Font::Load(AssetsDirectory() + "fonts/" + ui::kFontRegular, 18.0f);
    m_menuBar = std::make_unique<MenuBar>(AssetsDirectory());
    m_logoutMenu = std::make_unique<LogoutMenu>(AssetsDirectory());
    m_bagWindow = std::make_unique<BagWindow>(AssetsDirectory());
    m_lootWindow = std::make_unique<LootWindow>(AssetsDirectory());
    m_skillsWindow = std::make_unique<SkillsWindow>(AssetsDirectory());
    m_characterWindow = std::make_unique<CharacterWindow>(AssetsDirectory());
    m_bankWindow = std::make_unique<BankWindow>(AssetsDirectory());
    m_characterName = m_options.name;
    m_settingsWindow = std::make_unique<SettingsWindow>(AssetsDirectory());
    m_accountScreen = std::make_unique<AccountScreen>(AssetsDirectory());
    m_accountScreen->SetFaces([this](std::uint8_t look) {
        const auto it = m_characterFaces.find(look);
        return it == m_characterFaces.end() ? 0u : it->second->Texture();
    });
    if (!m_options.packageSmoke && !m_options.benchmarkSeconds) {
        m_settingsPath = GameSettings::DefaultPath();
        m_settings.Load(m_settingsPath);
    }
    ApplySettings();
    profile::Mark("scene_ready");
    MV_INFO("Scene ready in {} ms", SDL_GetTicks() - start);
    Respawn();
    if (m_options.spawn) {
        const glm::vec2 s = *m_options.spawn;
        m_player.position = glm::vec3(s.x, m_scene->collision->GroundHeight(s.x, s.y, tutorial::TerrainHeight(s.x, s.y) + 1.5f, 0.0f), s.y);
    }
    if (m_options.moveTo) {
        const glm::vec2 t = *m_options.moveTo;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), true);
    }
    if (m_options.waypoint) {
        m_worldMap->SetWaypoint(Waypoint{*m_options.waypoint, "Marked spot"});
    }
    if (m_options.openMap) {
        ToggleWorldMap();
    }
    // Developer shortcuts: applied here now, and sent to the server once we join (only --dev servers accept them).
    for (const auto& [id, stage] : m_options.questStage) {
        m_devSetup.quests.emplace_back(id, stage == "complete" ? QuestStage::Complete : QuestStage::Active);
    }
    m_devSetup.items = m_options.items;
    m_devSetup.xp = m_options.startXp;
    game::ApplyDevSetup(m_character, m_devSetup);
    if (m_options.chop && GatherCount() > 0) {
        int nearest = 0;
        for (int i = 1; i < static_cast<int>(GatherCount()); ++i) {
            if (glm::distance(GatherBase(i), m_player.position) < glm::distance(GatherBase(nearest), m_player.position)) {
                nearest = i;
            }
        }
        GoChop(nearest);
    }
    if (m_options.fight) {
        m_fightOnStart = true; // once the creatures are known (online, when the server first reports them)
    }
    if (m_options.gate && m_gates.Count() > 0) {
        GoUseGate(0);
    }
    if (m_options.openBag) {
        ToggleBag();
    }
    if (m_options.dropFirst) {
        DropFromBag(0);
    }
    if (m_options.openSkills) {
        ToggleSkills();
    }
    if (m_options.openCharacter) {
        ToggleCharacter();
    }
    m_xpBarShown = static_cast<float>(m_character.experience.Level()) + m_character.experience.Progress();
    if (m_options.questHint) {
        m_questLogHintShown = true;
        m_questLogHintTime = 0.0f;
        m_menuBar->Find("quests")->highlighted = true;
    }
    if (m_options.openQuestLog) {
        ToggleQuestJournal();
    }
    if (m_options.openSettings) {
        ToggleSettings();
    }
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        if (m_npcs[static_cast<std::size_t>(i)].id == m_options.selectNpc) SelectNpc(i);
    }
    if (m_options.talk && !m_npcs.empty()) {
        TalkTo(0);
    }
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        if (m_npcs[static_cast<std::size_t>(i)].id == m_options.talkTo) TalkTo(i);
    }
    if (!m_options.ask.empty() && m_dialogue->Ask(m_options.ask)) m_dialogue->Advance(); // shown whole
    if (m_options.openStaff && PlayingOffline()) {
        m_characterRole = game::Role::Admin; // to look at the window; the server never takes the client's word for it
        m_offlineReports = {
            {3, "Bram", "Grimsby", game::ReportCategory::Spam, game::ReportStatus::Open,
                "Kept shouting about a website selling gold in chat by the pig pen, over and over for about ten minutes.", "", "", "2026-12-17 14:05", ""},
            {2, "Alice", "Toadface", game::ReportCategory::OffensiveName, game::ReportStatus::InReview,
                "Their name is meant to insult another player.", "Asked them to choose a new name.", "Charlie", "2026-12-16 19:40", "2026-12-16 20:02"},
            {1, "Tester", "Speedy", game::ReportCategory::Cheating, game::ReportStatus::Resolved,
                "Running much faster than anyone else, straight through the fence on the hill path.", "Speed hack confirmed in the server log.", "Charlie",
                "2026-12-15 09:12", "2026-12-15 10:30"},
        };
    }
    if (m_options.openReport) ToggleReportWindow();
    if (m_options.openStaff) ToggleStaffReports();
    if (m_options.cameraPosition) {
        m_mode = CameraMode::Fly;
        m_flyCamera = FlyCamera(*m_options.cameraPosition, 90.0f, 0.0f);
        m_flyCamera.LookAt(m_options.cameraLookAt.value_or(*m_options.cameraPosition + glm::vec3(0, 0, 1)));
    }

    StartNetwork();
    Diagnostics::Client().Record(Diagnostics::Event::Ready);

    MV_INFO("Controls: left click to move (hold to steer) | arrow keys or right-drag to turn camera | wheel zoom | Space jump | Shift walk | Esc settings | F1 fly camera");
}

void MiravelleClient::ReloadContentIfChanged()
{
    // Edited quest files show up straight away (the words; on a server, progress still comes from it).
    if (!m_contentWatcher || m_time - m_lastContentCheck < 1.0f) return;
    m_lastContentCheck = m_time;
    if (!m_contentWatcher->Changed()) return;
    std::vector<std::string> errors;
    if (!game::LoadContent(m_contentWatcher->Directory(), errors)) {
        Diagnostics::Client().Record(Diagnostics::Event::ReloadFailed);
        MV_WARN("Quest files changed but have problems, so the old ones stay in use:");
        for (const std::string& e : errors) MV_WARN("  {}", e);
        ShowMessage("The quest files have a problem (see the log).", {0.95f, 0.5f, 0.45f, 1.0f});
        return;
    }
    game::RefreshQuests(m_character.quests);
    game::UpdateObjectives(m_character);
    MV_INFO("Reloaded quests");
    ShowMessage("Quests reloaded.", {0.5f, 0.72f, 0.95f, 1.0f});
}

void MiravelleClient::OnUpdate(float deltaSeconds)
{
    m_time += deltaSeconds;
    if (m_options.benchmarkSeconds && PlayingOffline()) {
        const double elapsed = profile::RouteSeconds();
        if (m_options.benchmarkTransition && elapsed >= 1.0 && !game::OnMainland(m_character)) {
            profile::Mark("transition_start");
            game::DevSetup setup;
            setup.quests.emplace_back(game::kMainlandQuest, QuestStage::Complete);
            game::ApplyDevSetup(m_character, setup);
            const auto p = mainland::kArrival;
            m_player.position = {p.x, tutorial::TerrainHeight(p.x, p.y), p.y};
            FaceSpawn();
        }
        if (elapsed > 0) profile::Mark("scripted_camera");
        m_orbitCamera.SetYawDegrees(static_cast<float>(elapsed * 12.0));
    }
    if (!m_inAccountScreens && !PlayingOffline()) {
        m_login.Poll(LocalClock()); // keep character selection available during a world outage
        UpdateNetwork(deltaSeconds);
        if (WorldPaused()) {
            // Guest connections can be pending before the first gameplay frame.
            if (m_net.GetStatus() == NetSession::Status::Connecting) {
                m_orbitCamera.Update(m_player.position + glm::vec3(0, 1.62f, 0), deltaSeconds, &tutorial::TerrainHeight);
            }
            GetWindow().SetTextInput(false);
            UpdateTitle(deltaSeconds);
            return;
        }
    }
    ReloadContentIfChanged();
    if (PlayingOffline() && !m_inAccountScreens) UpdateOfflineCombat(deltaSeconds);
    AnimateCreatures(deltaSeconds);
    UpdateCombatTargets(deltaSeconds);
    UpdateSpellEffects(deltaSeconds);
    UpdateGates(deltaSeconds);
    UpdateGroundItems(deltaSeconds);
    UpdateExamining();
    // A selected person is let go once you've walked well away from them (or they've gone).
    if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        if (glm::distance(n.position, m_player.position) > kNpcSelectRange || !NpcShown(n)) m_selectedNpc = -1;
    }
    // The same for a creature, unless you're still fighting it.
    if (m_selected != 0 && m_selected != m_attackTarget && m_selected != m_attacking) {
        const auto it = m_creatureViews.find(m_selected);
        if (it == m_creatureViews.end() || glm::distance(it->second.shown, glm::vec2(m_player.position.x, m_player.position.z)) > kNpcSelectRange) m_selected = 0;
    }

    if (m_inAccountScreens) {
        UpdateAccountScreens(deltaSeconds);
        UpdateNpcs(deltaSeconds);
        GetWindow().SetTextInput(m_accountScreen->WantsTextInput());
        UpdateFireLights(Shown(), m_time);
        UpdateTitle(deltaSeconds);
        return;
    }
    if (m_mode == CameraMode::Player) {
        UpdatePlayer(deltaSeconds);
    } else {
        UpdateFlyCamera(deltaSeconds);
    }
    m_jumpQueued = false;
    m_clickMarker.Update(deltaSeconds);
    m_wakeFade = std::max(0.0f, m_wakeFade - deltaSeconds / 5.0f);
    m_waypointMarker.Update(deltaSeconds);
    UpdateNpcs(deltaSeconds);
    UpdateRemoteCharacters(deltaSeconds);
    UpdateSmelting(deltaSeconds);
    UpdateFishing(deltaSeconds);
    UpdateCooking(deltaSeconds);
    UpdateGathering(deltaSeconds);

    m_worldMap->Update(deltaSeconds, {m_player.position.x, m_player.position.z});
    UpdateWaypoint();
    UpdateChat();
    UpdateReports();
    if (const std::optional<std::string> quest = m_journal->TakeAbandoned()) {
        if (PlayingOffline()) {
            game::Events events;
            game::AbandonQuest(m_character, *quest, events);
            ApplyGameEvents(events);
        } else {
            m_net.AbandonQuest(*quest); // the server answers with what happened
        }
    }
    GetWindow().SetTextInput(m_worldMap->WantsTextInput() || m_chat->IsTyping() || m_reportWindow->IsOpen() || m_staffWindow->IsOpen());

    UpdateFireLights(Shown(), m_time);
    UpdateParticles(deltaSeconds);
    UpdateTitle(deltaSeconds);
}

void MiravelleClient::OnShutdown()
{
    MV_INFO("Client shutting down");
    m_net.Shutdown();
    m_login.Close();
    m_minimap.reset();
    m_scene.reset();
    m_burnedScene.reset();
    m_renderer.reset();
}

void MiravelleClient::UpdateTitle(float deltaSeconds)
{
    m_titleTimer += deltaSeconds;
    ++m_framesSinceTitle;
    if (m_titleTimer < 0.5f) {
        return;
    }
    const float fps = static_cast<float>(m_framesSinceTitle) / m_titleTimer;
    const glm::vec3 p = m_mode == CameraMode::Fly ? m_flyCamera.Position() : m_player.position;
    const char* mode = m_mode == CameraMode::Fly ? "Fly camera (F1 to walk)" : "Click to move, arrow keys to turn (F1 to fly)";
    GetWindow().SetTitle(std::format("{}  |  {:.0f} FPS  |  pos {:.0f}, {:.0f}, {:.0f}  |  {}", BaseTitle(), fps, p.x, p.y, p.z, mode));
    m_titleTimer = 0.0f;
    m_framesSinceTitle = 0;
}

} // namespace mv
