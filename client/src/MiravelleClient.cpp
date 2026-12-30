#include "MiravelleClient.h"
#include "Diagnostics.h"
#include <stdexcept>
#include "world/DayNight.h"

#include "miravelle/shared/world/MainlandTerrain.h"
#include "miravelle/shared/world/TutorialTerrain.h"
#include "ui/Theme.h"

#include "miravelle/shared/Log.h"

#include <glad/glad.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "miravelle/shared/game/Chat.h"
#include "miravelle/shared/Version.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <SDL3/SDL.h>

#include <cctype>
#include <cstring>
#include <random>
#include <cmath>
#include <filesystem>
#include <format>
#include <string>
#include <utility>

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

constexpr float kRunSpeed = 6.0f;   // default movement, m/s
constexpr float kWalkSpeed = 2.4f;  // while holding Shift
constexpr float kFlySpeed = 12.0f;
constexpr float kFlyFastSpeed = 40.0f;
constexpr float kArriveDistance = 0.25f;

// Shortest signed angle from a to b (radians).
float AngleDelta(float a, float b)
{
    float d = std::fmod(b - a + glm::pi<float>(), glm::two_pi<float>());
    if (d < 0.0f) d += glm::two_pi<float>();
    return d - glm::pi<float>();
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

    const Uint64 start = SDL_GetTicks();
    m_scene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle());
    m_mainland = std::make_unique<TutorialCastleScene>(BuildMainland(*m_scene->collision));
    {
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
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor, glm::vec2(-tutorial::kWorldHalfSize), glm::vec2(tutorial::kWorldHalfSize));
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
    m_menuBar->Add({"character", "Character", "C", MenuBar::Icon::Character});
    m_menuBar->Add({"skills", "Skills", "K", MenuBar::Icon::Skills});
    m_menuBar->Add({"quests", "Quest Log", "Q", MenuBar::Icon::QuestLog});
    m_menuBar->Add({"bag", "Bag", "B", MenuBar::Icon::Bag});
    m_menuBar->Add({"settings", "Settings", "Esc", MenuBar::Icon::Settings});
    m_menuBar->Add({"logout", "Log Out or Exit", "", MenuBar::Icon::Power});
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
    if (!m_options.packageSmoke) {
        m_settingsPath = GameSettings::DefaultPath();
        m_settings.Load(m_settingsPath);
    }
    ApplySettings();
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

void MiravelleClient::Respawn()
{
    m_player = CharacterState{};
    m_player.position = m_scene->spawnPosition;
    m_drawOffset = glm::vec3(0.0f);
    FaceSpawn();
}

void MiravelleClient::FaceSpawn()
{
    InterruptActivities(game::ActivityChange::Reset);
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees); // character yaw: 0 faces +Z
    m_orbitCamera.SetYawDegrees(m_scene->spawnYawDegrees);
    m_destination.reset();
    m_route.clear();
}

glm::vec2 MiravelleClient::CursorPixels() const
{
    // Into the pixels the last frame was drawn at (the projection used for picking was made for that size).
    const Window& window = GetWindow();
    const glm::vec2 pixel = window.CursorPixels();
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(window.Handle(), &pw, &ph);
    if (pw > 0 && ph > 0) return pixel * glm::vec2(static_cast<float>(window.PixelWidth()) / pw, static_cast<float>(window.PixelHeight()) / ph);
    return pixel;
}

void MiravelleClient::PixelRay(glm::vec2 pixel, glm::vec3& origin, glm::vec3& direction) const
{
    const Window& window = GetWindow();
    const float w = static_cast<float>(window.PixelWidth());
    const float h = static_cast<float>(window.PixelHeight());
    const glm::vec2 ndc(2.0f * pixel.x / w - 1.0f, 1.0f - 2.0f * pixel.y / h);

    // The ray's direction in the camera's own space (no big world coordinates in it), then turned into the world's,
    // starting from the camera itself. In doubles: the mainland is far from the origin.
    const glm::dmat4 invProjection = glm::inverse(glm::dmat4(m_lastProjection));
    glm::dvec4 nearPoint = invProjection * glm::dvec4(ndc, -1.0, 1.0);
    glm::dvec4 farPoint = invProjection * glm::dvec4(ndc, 1.0, 1.0);
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;
    const glm::dmat4 invView = glm::inverse(glm::dmat4(m_lastView));
    const glm::dvec3 n = glm::dvec3(invView * glm::dvec4(glm::dvec3(nearPoint), 1.0));
    const glm::dvec3 f = glm::dvec3(invView * glm::dvec4(glm::dvec3(farPoint), 1.0));
    origin = glm::vec3(n);
    direction = glm::vec3(glm::normalize(f - n));
}

bool MiravelleClient::CursorRaycast(const glm::vec3& origin, const glm::vec3& direction, glm::vec3& hit) const
{
    RayMemo& m = m_rayMemo;
    if (m.time != m_time || m.scene != m_scene.get() || m.origin != origin || m.direction != direction) {
        m = {origin, direction, glm::vec3(0.0f), m_time, m_scene.get(), false};
        m.found = m_scene->collision->Raycast(origin, direction, 400.0f, m.hit);
    }
    hit = m.hit;
    return m.found;
}

std::optional<glm::vec3> MiravelleClient::PickWorld(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (CursorRaycast(origin, direction, hit)) {
        return hit;
    }
    return std::nullopt;
}

int MiravelleClient::PickNpc(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // Something solid in front of them (a wall) blocks the click.
    const float blocked = CursorRaycast(origin, direction, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    int best = -1;
    float bestDistance = blocked;
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        if (!game::NpcPresent(m_character, m_npcs[static_cast<std::size_t>(i)].id)) continue;
        const float t = m_npcs[static_cast<std::size_t>(i)].RayHit(origin, direction);
        if (t > 0.0f && t < bestDistance) {
            best = i;
            bestDistance = t;
        }
    }
    return best;
}

void MiravelleClient::SpawnNpcs()
{
    // Who they are and where they stand come from the shared game rules (the server needs them too);
    // how they look is up to the client.
    auto place = [&](Npc& npc, const char* id) {
        const game::NpcDef* def = game::FindNpc(id);
        npc.id = def->id;
        npc.name = def->name;
        // On whatever they stand on near the ground (steps, a floor), not on a roof over their heads.
        // The jetty is more than three metres above the lake bed. Probe from above the water for Tobin.
        const float near = npc.id == "tobin" ? tutorial::LakeWaterLevel() + 1.0f
                                             : tutorial::TerrainHeight(def->position.x, def->position.y) + 3.0f;
        npc.position = glm::vec3(def->position.x, m_scene->collision->GroundHeight(def->position.x, def->position.y, near, 0.0f), def->position.y);
        npc.yaw = npc.restingYaw = def->restingYaw;
        npc.level = def->level;
        npc.scale = def->scale;
    };

    Npc kyron;
    place(kyron, "kyron");
    CharacterAppearance look;
    look.travelPack = false;
    look.armour = true;
    look.beard = true;
    look.hair = {0.2f, 0.18f, 0.16f, 1.0f};
    look.tunic = {0.12f, 0.12f, 0.13f, 1.0f};
    look.trousers = {0.09f, 0.08f, 0.07f, 1.0f};
    look.metal = {0.34f, 0.34f, 0.36f, 1.0f};
    look.skin = {0.38f, 0.25f, 0.18f, 1.0f};
    kyron.model.emplace(look);
    m_npcs.push_back(std::move(kyron));

    // Lieutenant Kylia holds the courtyard inside the gate, watching the way in.
    Npc kylia;
    place(kylia, "kylia");
    CharacterAppearance officer;
    officer.travelPack = false;
    officer.armour = true;
    officer.female = true;
    officer.hair = {0.32f, 0.16f, 0.07f, 1.0f}; // auburn
    officer.skin = {0.62f, 0.45f, 0.34f, 1.0f};
    officer.tunic = {0.10f, 0.12f, 0.16f, 1.0f};
    officer.trousers = {0.10f, 0.09f, 0.08f, 1.0f};
    officer.metal = {0.42f, 0.42f, 0.45f, 1.0f};
    officer.tabard = {0.36f, 0.07f, 0.06f, 1.0f};
    kylia.model.emplace(officer);
    m_npcs.push_back(std::move(kylia));

    // Carla the Maid keeps house in the village square, looking out toward the lane from the castle.
    Npc carla;
    place(carla, "carla");
    CharacterAppearance maid;
    maid.travelPack = false;
    maid.female = true;
    maid.apron = true;
    maid.headscarf = true;
    maid.skin = {0.7f, 0.52f, 0.4f, 1.0f};
    maid.hair = {0.25f, 0.16f, 0.09f, 1.0f};
    maid.tunic = {0.3f, 0.24f, 0.2f, 1.0f};    // plain brown dress
    maid.trousers = {0.26f, 0.2f, 0.17f, 1.0f};
    maid.leather = {0.22f, 0.14f, 0.08f, 1.0f};
    maid.cloth = {0.86f, 0.83f, 0.74f, 1.0f};
    carla.model.emplace(maid);
    m_npcs.push_back(std::move(carla));

    // Chum the swineherd: a stocky villager in muddy work clothes, with a beard and a leather apron.
    Npc chum;
    place(chum, "chum");
    CharacterAppearance swineherd;
    swineherd.travelPack = false;
    swineherd.beard = true;
    swineherd.apron = true;
    swineherd.skin = {0.55f, 0.38f, 0.27f, 1.0f};
    swineherd.hair = {0.36f, 0.24f, 0.13f, 1.0f}; // sandy brown
    swineherd.tunic = {0.27f, 0.3f, 0.2f, 1.0f};  // faded green smock
    swineherd.trousers = {0.2f, 0.15f, 0.1f, 1.0f};
    swineherd.leather = {0.18f, 0.11f, 0.06f, 1.0f};
    swineherd.cloth = {0.42f, 0.3f, 0.2f, 1.0f};  // the apron, stained brown
    chum.model.emplace(swineherd);
    m_npcs.push_back(std::move(chum));

    // Father Joshua, the monk of the hill: a brown habit with a rope belt, tonsured, with a grey beard.
    Npc joshua;
    place(joshua, "father_joshua");
    CharacterAppearance monk;
    monk.travelPack = false;
    monk.robe = true;
    monk.tonsure = true;
    monk.beard = true;
    monk.skin = {0.6f, 0.44f, 0.33f, 1.0f};
    monk.hair = {0.42f, 0.4f, 0.38f, 1.0f};     // grey
    monk.tunic = {0.24f, 0.16f, 0.1f, 1.0f};    // the brown habit
    monk.trousers = monk.tunic;
    monk.leather = {0.2f, 0.13f, 0.08f, 1.0f};  // sandals
    monk.cloth = {0.62f, 0.55f, 0.4f, 1.0f};    // rope
    joshua.model.emplace(monk);
    m_npcs.push_back(std::move(joshua));

    // Father Abraham, who stayed with the village chapel: a younger monk in a dark grey habit, dark hair round his tonsure.
    Npc abraham;
    place(abraham, "father_abraham");
    CharacterAppearance chaplain = monk;
    chaplain.beard = false;
    chaplain.skin = {0.5f, 0.34f, 0.24f, 1.0f};
    chaplain.hair = {0.1f, 0.07f, 0.05f, 1.0f};
    chaplain.tunic = {0.17f, 0.17f, 0.18f, 1.0f}; // weathered grey habit
    chaplain.trousers = chaplain.tunic;
    chaplain.cloth = {0.5f, 0.44f, 0.32f, 1.0f};
    abraham.model.emplace(chaplain);
    m_npcs.push_back(std::move(abraham));

    // Sam the miner: broad and bearded, in dusty work clothes with a leather apron.
    Npc sam;
    place(sam, "sam");
    CharacterAppearance miner;
    miner.travelPack = false;
    miner.beard = true;
    miner.apron = true;
    miner.skin = {0.58f, 0.41f, 0.3f, 1.0f};
    miner.hair = {0.15f, 0.12f, 0.1f, 1.0f};      // near black, greying with dust
    miner.tunic = {0.33f, 0.3f, 0.27f, 1.0f};     // dusty grey shirt
    miner.trousers = {0.22f, 0.19f, 0.16f, 1.0f};
    miner.leather = {0.24f, 0.16f, 0.1f, 1.0f};
    miner.cloth = {0.3f, 0.21f, 0.13f, 1.0f};     // the apron, scuffed leather
    sam.model.emplace(miner);
    m_npcs.push_back(std::move(sam));

    // Jones the smith: thickset and bald, soot on his shirt, a heavy leather apron and a short grey beard.
    Npc jones;
    place(jones, "jones");
    CharacterAppearance smith = miner;
    smith.skin = {0.47f, 0.32f, 0.22f, 1.0f};
    smith.hair = {0.45f, 0.44f, 0.42f, 1.0f};    // grey
    smith.tunic = {0.22f, 0.2f, 0.19f, 1.0f};    // soot-dark shirt
    smith.trousers = {0.16f, 0.13f, 0.11f, 1.0f};
    smith.cloth = {0.36f, 0.22f, 0.11f, 1.0f};   // the apron, thick and scorched
    jones.model.emplace(smith);
    m_npcs.push_back(std::move(jones));

    // Tobin the fisherman: weathered and bearded, in an oilskin-green smock and a knitted cap, rod out over the lake.
    Npc tobin;
    place(tobin, "tobin");
    CharacterAppearance fisher;
    fisher.travelPack = false;
    fisher.beard = true;
    fisher.headscarf = true;                       // his knitted cap
    fisher.fishingRod = true;
    fisher.lineDrop = 0.55f;                       // from the planks to the water
    fisher.skin = {0.6f, 0.42f, 0.3f, 1.0f};
    fisher.hair = {0.5f, 0.46f, 0.4f, 1.0f};       // salt and pepper
    fisher.tunic = {0.16f, 0.22f, 0.15f, 1.0f};    // oilskin green
    fisher.trousers = {0.16f, 0.14f, 0.12f, 1.0f};
    fisher.leather = {0.12f, 0.09f, 0.06f, 1.0f};  // tall waders
    fisher.cloth = {0.42f, 0.16f, 0.1f, 1.0f};     // the cap, rust red
    tobin.model.emplace(fisher);
    m_npcs.push_back(std::move(tobin));

    // Rona, Tobin's wife: grey-haired and sturdy, in a russet dress and a shawl, an apron for the day's gutting.
    Npc rona;
    place(rona, "rona");
    CharacterAppearance wife;
    wife.travelPack = false;
    wife.female = true;
    wife.apron = true;
    wife.cooking = true; // always a fish on the go
    wife.skin = {0.64f, 0.46f, 0.35f, 1.0f};
    wife.hair = {0.55f, 0.52f, 0.48f, 1.0f};      // greying
    wife.tunic = {0.36f, 0.18f, 0.1f, 1.0f};      // russet dress
    wife.trousers = {0.3f, 0.15f, 0.09f, 1.0f};
    wife.leather = {0.16f, 0.11f, 0.07f, 1.0f};
    wife.cloth = {0.62f, 0.58f, 0.48f, 1.0f};     // the apron, well scrubbed
    rona.model.emplace(wife);
    m_npcs.push_back(std::move(rona));

    // Mage Sebridon: tall and old, in midnight-blue robes and a wide-brimmed pointed hat, a long white beard,
    // and a staff topped with a violet crystal.
    Npc sebridon;
    place(sebridon, "sebridon");
    CharacterAppearance mage;
    mage.travelPack = false;
    mage.robe = true;
    mage.beard = true;
    mage.longBeard = true;
    mage.wizardHat = true;
    mage.staff = true;
    mage.skin = {0.62f, 0.47f, 0.38f, 1.0f};
    mage.hair = {0.78f, 0.77f, 0.74f, 1.0f};      // white
    mage.tunic = {0.08f, 0.09f, 0.24f, 1.0f};     // midnight-blue robes
    mage.trousers = mage.tunic;
    mage.leather = {0.14f, 0.1f, 0.2f, 1.0f};
    mage.cloth = {0.10f, 0.09f, 0.28f, 1.0f};     // the hat and sash, a shade brighter
    sebridon.model.emplace(mage);
    m_npcs.push_back(std::move(sebridon));

    // King Joshua the Undying: Father Joshua's face and grey beard, but in plate again, a royal blue tabard with the
    // guild's gold over it, a crown, a long blue cape, and his sword at his side.
    Npc king;
    place(king, "king_joshua");
    CharacterAppearance regal;
    regal.travelPack = false;
    regal.armour = true;
    regal.beard = true;
    regal.crown = true;
    regal.cape = true;
    regal.skin = monk.skin;
    regal.hair = monk.hair;
    regal.tunic = {0.12f, 0.14f, 0.26f, 1.0f};
    regal.trousers = {0.1f, 0.1f, 0.12f, 1.0f};
    regal.leather = {0.18f, 0.12f, 0.07f, 1.0f};
    regal.tabard = {0.1f, 0.14f, 0.42f, 1.0f};   // royal blue
    regal.cloth = {0.12f, 0.16f, 0.48f, 1.0f};   // the cape
    king.model.emplace(regal);
    king.model->SetWearing(false, true, true);
    king.model->SetHoldingSword(true);
    m_npcs.push_back(std::move(king));

    // King Vedrick, Joshua's younger brother: the same grey eyes, a brown beard, no armour but a king's robes, in
    // the blue of his house with a crimson cape, and the crown.
    Npc vedrick;
    place(vedrick, "king_vedrick");
    CharacterAppearance robes;
    robes.travelPack = false;
    robes.beard = true;
    robes.crown = true;
    robes.cape = true;
    robes.skin = monk.skin;
    robes.hair = {0.22f, 0.14f, 0.08f, 1.0f};
    robes.tunic = {0.08f, 0.11f, 0.36f, 1.0f};
    robes.trousers = {0.07f, 0.07f, 0.1f, 1.0f};
    robes.leather = {0.2f, 0.13f, 0.06f, 1.0f};
    robes.cloth = {0.42f, 0.05f, 0.05f, 1.0f}; // the cape
    vedrick.model.emplace(robes);
    m_npcs.push_back(std::move(vedrick));

    // The Goblin General: a huge goblin in blackened plate and a blood-red tabard, one of the Dragon's own.
    Npc general;
    place(general, "goblin_general");
    CharacterAppearance warlord;
    warlord.travelPack = false;
    warlord.armour = true;
    warlord.skin = {0.22f, 0.32f, 0.12f, 1.0f};     // dark, mottled green
    warlord.hair = {0.04f, 0.03f, 0.03f, 1.0f};
    warlord.tunic = {0.08f, 0.07f, 0.07f, 1.0f};
    warlord.trousers = {0.07f, 0.06f, 0.05f, 1.0f};
    warlord.leather = {0.09f, 0.06f, 0.04f, 1.0f};
    warlord.metal = {0.16f, 0.15f, 0.16f, 1.0f};    // blackened plate
    warlord.tabard = {0.32f, 0.04f, 0.03f, 1.0f};   // the Dragon's red
    general.model.emplace(warlord);
    m_npcs.push_back(std::move(general));

    // Everyone else (the folk of Brightwater) is drawn from a few words about them, the rest of their look picked
    // from their name so it's always the same.
    for (const game::NpcDef& def : game::TutorialNpcs()) {
        if (std::any_of(m_npcs.begin(), m_npcs.end(), [&](const Npc& n) { return n.id == def.id; })) continue;
        const std::string& words = def.look;
        auto is = [&](const char* word) {
            for (std::size_t at = words.find(word); at != std::string::npos; at = words.find(word, at + 1)) {
                const std::size_t end = at + std::strlen(word);
                if ((at == 0 || words[at - 1] == ' ') && (end == words.size() || words[end] == ' ')) return true;
            }
            return false;
        };
        std::mt19937 random(static_cast<unsigned>(std::hash<std::string>{}(def.id)));
        auto pick = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); };
        auto shade = [&](glm::vec3 c) { return glm::vec4(c * pick(0.8f, 1.2f), 1.0f); };
        static const glm::vec3 kSkins[] = {{0.52f, 0.36f, 0.26f}, {0.44f, 0.29f, 0.2f}, {0.32f, 0.2f, 0.13f}, {0.2f, 0.12f, 0.08f}, {0.56f, 0.42f, 0.32f}};
        static const glm::vec3 kHair[] = {{0.07f, 0.045f, 0.03f}, {0.2f, 0.12f, 0.05f}, {0.32f, 0.18f, 0.07f}, {0.4f, 0.32f, 0.16f}, {0.03f, 0.03f, 0.03f}};
        static const glm::vec3 kCloth[] = {{0.14f, 0.2f, 0.1f}, {0.28f, 0.12f, 0.08f}, {0.12f, 0.14f, 0.26f}, {0.3f, 0.24f, 0.12f},
            {0.22f, 0.1f, 0.18f}, {0.18f, 0.16f, 0.14f}, {0.32f, 0.28f, 0.2f}, {0.1f, 0.18f, 0.2f}};
        auto any = [&](const auto& list) { return list[static_cast<std::size_t>(pick(0.0f, static_cast<float>(std::size(list)) - 0.001f))]; };
        CharacterAppearance v;
        v.travelPack = false;
        v.female = is("female");
        v.skin = glm::vec4(any(kSkins), 1.0f);
        v.hair = is("elder") ? glm::vec4(glm::vec3(0.55f, 0.53f, 0.5f) * pick(0.8f, 1.1f), 1.0f) : glm::vec4(any(kHair), 1.0f);
        v.tunic = shade(any(kCloth));
        v.trousers = shade(any(kCloth) * 0.7f);
        v.leather = shade({0.17f, 0.1f, 0.06f});
        v.beard = is("beard");
        v.longBeard = v.beard && is("elder");
        v.apron = is("apron") || is("smith");
        v.headscarf = is("headscarf");
        v.robe = is("robe");
        v.cooking = is("cook");
        v.cloth = is("smith") ? glm::vec4(0.2f, 0.13f, 0.08f, 1.0f) : glm::vec4(glm::vec3(0.82f, 0.78f, 0.68f) * pick(0.85f, 1.05f), 1.0f);
        if (is("bard")) { // bright motley and a feathered hat's worth of colour
            v.tunic = {0.5f, 0.12f, 0.1f, 1.0f};
            v.trousers = {0.4f, 0.32f, 0.08f, 1.0f};
        }
        if (is("guard")) { // the king's guard: plate, and the royal blue
            v.armour = true;
            v.tabard = {0.05f, 0.09f, 0.34f, 1.0f};
            v.metal = {0.42f, 0.42f, 0.45f, 1.0f};
        }
        // The Heroes' Guild, and royalty.
        if (is("warrior")) { // plate and a tabard in their own colours
            static const glm::vec3 kTabards[] = {{0.4f, 0.05f, 0.05f}, {0.05f, 0.25f, 0.25f}, {0.08f, 0.08f, 0.1f}, {0.12f, 0.24f, 0.06f}};
            v.armour = true;
            v.tabard = glm::vec4(any(kTabards), 1.0f);
            v.metal = {0.5f, 0.5f, 0.53f, 1.0f};
        }
        if (is("mage")) { // robes of deep blue or violet, a tall hat to match, a staff with a crystal
            static const glm::vec3 kRobes[] = {{0.08f, 0.1f, 0.32f}, {0.22f, 0.08f, 0.32f}, {0.06f, 0.2f, 0.28f}};
            v.robe = true;
            v.tunic = shade(any(kRobes));
            v.cloth = v.tunic * 0.8f + glm::vec4(0.0f, 0.0f, 0.0f, 0.2f);
            v.wizardHat = true;
            v.staff = true;
            v.staffGlow = {0.6f, 1.6f, 3.0f, 0.0f};
            v.longBeard = v.beard;
        }
        if (is("necromancer")) { // black, pale, and a staff burning green
            v.robe = true;
            v.tunic = {0.04f, 0.04f, 0.05f, 1.0f};
            v.cloth = {0.12f, 0.1f, 0.1f, 1.0f};
            v.skin = {0.6f, 0.55f, 0.52f, 1.0f};
            v.hair = {0.02f, 0.02f, 0.02f, 1.0f};
            v.staff = true;
            v.staffGlow = {0.6f, 2.8f, 0.8f, 0.0f};
        }
        if (is("ranger")) { // greens and browns, quiver on the back
            v.tunic = shade({0.12f, 0.2f, 0.08f});
            v.trousers = shade({0.16f, 0.12f, 0.07f});
            v.travelPack = true;
        }
        if (is("druid")) { // a robe of moss and bark, a staff with an amber light
            v.robe = true;
            v.tunic = shade({0.16f, 0.2f, 0.09f});
            v.cloth = {0.32f, 0.24f, 0.12f, 1.0f};
            v.staff = true;
            v.staffGlow = {2.6f, 1.6f, 0.4f, 0.0f};
        }
        if (is("healer")) { // white, with a gold belt
            v.robe = true;
            v.tunic = {0.78f, 0.76f, 0.7f, 1.0f};
            v.cloth = {0.6f, 0.45f, 0.12f, 1.0f};
        }
        if (is("guildmaster")) { // plate under a violet cape, a staff crowned in gold light
            v.armour = true;
            v.tabard = {0.2f, 0.06f, 0.3f, 1.0f};
            v.metal = {0.55f, 0.5f, 0.42f, 1.0f};
            v.cape = true;
            v.cloth = {0.24f, 0.07f, 0.34f, 1.0f};
            v.staff = true;
            v.staffGlow = {3.0f, 2.0f, 0.6f, 0.0f};
            v.hair = {0.5f, 0.48f, 0.46f, 1.0f};
        }
        if (is("queen")) { // a gown of royal blue, a crown, a cape of deep red
            v.robe = true;
            v.tunic = {0.08f, 0.1f, 0.36f, 1.0f};
            v.crown = true;
            v.cape = true;
            v.cloth = {0.38f, 0.05f, 0.08f, 1.0f};
        }
        Npc n;
        place(n, def.id.c_str());
        n.model.emplace(v);
        n.wanders = !is("guard") && !is("chop") && !is("smith") && !is("cook") && !is("bard") && !is("clerk") && !is("queen") &&
                    !is("guildmaster") && !is("warrior"); // a clerk keeps to the counter
        if (is("warrior")) {
            n.model->SetWearing(true, true, true);
            n.model->SetHoldingSword(true);
        }
        if (is("guard")) {
            n.model->SetWearing(true, true, true);
            n.model->SetHoldingSword(true);
        }
        if (is("chop")) {
            n.model->SetHoldingAxe(true);
            n.model->SetChopping(true);
        }
        if (is("smith")) {
            n.model->SetHoldingPickaxe(true);
            n.model->SetSwingingPickaxe(true);
            n.model->SetChopping(true);
        }
        m_npcs.push_back(std::move(n));
    }

    // NPCs are solid: you walk around them, not through them.
    for (Npc& npc : m_npcs) {
        npc.home = npc.position;
        npc.lookYaw = npc.restingYaw;
        npc.seed = static_cast<unsigned>(std::hash<std::string>{}(npc.id)) | 1u;
        npc.wait = 1.0f + static_cast<float>(npc.seed % 700) / 100.0f; // not all setting off at once
        // Someone who only turns up later (the Goblin General) mustn't block the road before then,
        // and someone strolling about can't be a post standing where they started.
        if (const game::NpcDef* def = game::FindNpc(npc.id); (def && !def->appearsWith.empty()) || npc.wanders) continue;
        m_scene->collision->AddCylinder({npc.position.x, npc.position.z}, Npc::kRadius - 0.05f, npc.position.y, npc.position.y + Npc::kHeight);
    }
}

void MiravelleClient::TalkTo(int npc)
{
    const Npc& n = m_npcs[static_cast<std::size_t>(npc)];
    const glm::vec2 here(m_player.position.x, m_player.position.z);
    const glm::vec2 at(n.position.x, n.position.z);
    if (glm::distance(here, at) <= Npc::kTalkDistance) {
        StartConversation(npc);
        return;
    }
    // Walk up to them, stopping a pace away on our side.
    m_dialogue->Close();
    m_talkingTo = -1;
    m_talkTarget = npc;
    const glm::vec2 spot = at + glm::normalize(here - at) * (n.Radius() + 0.85f);
    SetDestination(glm::vec3(spot.x, m_scene->collision->GroundHeight(spot.x, spot.y, n.position.y + 1.0f, 0.6f), spot.y), false);
}

void MiravelleClient::StartConversation(int npc)
{
    Npc& n = m_npcs[static_cast<std::size_t>(npc)];
    m_talkTarget = -1;
    m_talkingTo = npc;
    m_destination.reset();
    m_route.clear();
    m_holdingMove = false;
    // Turn to face each other.
    const glm::vec2 toNpc = glm::vec2(n.position.x, n.position.z) - glm::vec2(m_player.position.x, m_player.position.z);
    if (glm::length(toNpc) > 0.01f) {
        m_playerYaw = std::atan2(toNpc.x, toNpc.y);
    }
    // A teller, once you have an account: straight to the bank (unless there's a quest to see to with them first).
    if (game::IsTeller(n.id) && game::HasBank(m_character) && game::QuestMarkerFor(m_character, n.id).empty()) {
        m_talkingTo = -1;
        OpenBank(npc);
        return;
    }
    // Others may speak up in the conversation ("@id: words"): everyone's names, and the player's own.
    std::map<std::string, std::string> names{{"you", m_characterName.empty() ? std::string("Traveller") : m_characterName}};
    for (const Npc& other : m_npcs) names[other.id] = other.name;
    m_dialogue->SetNames(std::move(names));
    m_dialogue->Open(n.name, game::DialogueFor(m_character, n.id), game::QuestionsFor(m_character, n.id));
    MV_INFO("Talking to {}", n.name);
}

void MiravelleClient::UpdateNpcs(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived next to the NPC we were walking to.
    if (m_talkTarget >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkTarget)];
        const float apart = glm::distance(here, glm::vec2(n.position.x, n.position.z));
        if (apart <= Npc::kTalkDistance) {
            StartConversation(m_talkTarget);
        } else if (!m_destination && apart <= Npc::kTalkDistance + 1.2f) {
            StartConversation(m_talkTarget); // as near as we can get: across a counter, say
        } else if (!m_destination) {
            m_talkTarget = -1; // couldn't get there
        }
    }

    // The bank closes when you walk away from the counter.
    if (m_bankWindow->IsOpen() && m_bankTeller >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_bankTeller)];
        if (glm::distance(here, glm::vec2(n.position.x, n.position.z)) > game::kTalkLeaveDistance) m_bankWindow->Close();
    }
    if (!m_bankWindow->IsOpen()) m_bankTeller = -1;

    // The conversation ends when it's finished or you walk away.
    if (m_talkingTo >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkingTo)];
        if (!m_dialogue->IsOpen() || glm::distance(here, glm::vec2(n.position.x, n.position.z)) > 5.0f) {
            const bool finished = !m_dialogue->IsOpen() && m_dialogue->Finished();
            m_dialogue->Close();
            m_talkingTo = -1;
            if (finished) {
                FinishConversation(n);
            }
        }
    }

    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        Npc& n = m_npcs[static_cast<std::size_t>(i)];
        const bool attending = i == m_talkingTo || i == m_talkTarget; // stop for whoever wants a word
        float target = n.restingYaw;
        float wantSpeed = 0.0f;
        if (!n.dead) LiveNpc(n, attending, deltaSeconds, target, wantSpeed);
        // Face whoever they're talking to, otherwise wherever their day takes them.
        if (i == m_talkingTo) {
            const glm::vec2 toPlayer = here - glm::vec2(n.position.x, n.position.z);
            target = std::atan2(toPlayer.x, toPlayer.y);
        }
        n.speed += (wantSpeed - n.speed) * std::min(1.0f, deltaSeconds * 4.0f);
        n.yaw += AngleDelta(n.yaw, target) * std::min(1.0f, deltaSeconds * (n.speed > 0.2f ? 4.0f : 2.5f));
        // Whoever's page it is moves their mouth: the one we're talking to, or someone else there who speaks up.
        const std::string speaker = m_dialogue->IsOpen() && m_talkingTo >= 0 ? m_dialogue->CurrentTag() : std::string();
        const bool speaking = m_dialogue->Speaking() && (speaker.empty() ? i == m_talkingTo : speaker == n.id);
        n.model->SetTalking(speaking || (!attending && n.gesture > 0.0f));
        // Fallen, or (if the story is undone) back at what they were doing.
        if (const bool dead = game::NpcDead(m_character, n.id); dead != n.dead) {
            n.dead = dead;
            n.model->SetCooking(!dead && n.id == "rona");
            n.model->SetFishing(!dead && n.id == "tobin");
            n.yaw = n.restingYaw;
            if (dead && m_selectedNpc == i) m_selectedNpc = -1;
        }
        n.model->Animate(n.speed, true, deltaSeconds);
    }
    m_dialogue->Update(deltaSeconds);
    // One conversation leading into the next: Kylia giving new orders as soon as you've reported, say.
    if (m_followUpNpc >= 0 && !m_dialogue->IsOpen()) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_followUpNpc)];
        // Online, the server's answer takes a moment: until it arrives they'd only repeat themselves.
        const bool somethingNew = game::DialogueFor(m_character, n.id) != m_followUpRead;
        if (somethingNew && game::QuestMarkerFor(m_character, n.id) == "!" && glm::distance(n.position, m_player.position) < Npc::kTalkDistance + 1.5f) {
            const int npc = m_followUpNpc;
            m_followUpNpc = -1;
            StartConversation(npc);
        } else if (m_time > m_followUpUntil) {
            m_followUpNpc = -1;
        }
    }
    constexpr float kBannerSeconds = 4.0f;
    m_progressTime += deltaSeconds;
    if (!m_banners.empty() && (m_bannerTime += deltaSeconds) > kBannerSeconds) {
        m_banners.pop_front();
        m_bannerTime = 0.0f;
    }
    // The XP bar fills smoothly rather than jumping.
    const float xpTarget = static_cast<float>(m_character.experience.Level()) + m_character.experience.Progress();
    m_xpBarShown += (xpTarget - m_xpBarShown) * std::min(1.0f, deltaSeconds * 4.0f);
    if (std::abs(xpTarget - m_xpBarShown) < 0.0005f) {
        m_xpBarShown = xpTarget;
    }
    if (m_questLogHintTime >= 0.0f) {
        m_questLogHintTime += deltaSeconds;
    }
}

void MiravelleClient::LiveNpc(Npc& n, bool attending, float dt, float& yaw, float& speed)
{
    auto roll = [&n] { // 0..1, the NPC's own dice
        n.seed = n.seed * 1664525u + 1013904223u;
        return static_cast<float>(n.seed >> 8) / 16777216.0f;
    };
    n.gesture = std::max(0.0f, n.gesture - dt);
    yaw = n.lookYaw;
    if (attending) {
        n.walking = false;
        n.wait = std::max(n.wait, 3.0f);
        return;
    }
    const CollisionWorld& world = *m_scene->collision;
    if (n.walking) {
        glm::vec2 to(n.heading.x - n.position.x, n.heading.z - n.position.z);
        const float left = glm::length(to);
        if (left < 0.15f) {
            n.walking = false;
            n.wait = 3.0f + roll() * 7.0f;
            n.lookYaw = n.yaw;
        } else {
            constexpr float kStroll = 1.1f;
            speed = kStroll * std::min(1.0f, left / 0.6f + 0.3f);
            to /= left;
            yaw = std::atan2(to.x, to.y);
            // Step along their facing (so they turn before walking off), and never through a wall or the player.
            const glm::vec2 forward(std::sin(n.yaw), std::cos(n.yaw));
            glm::vec2 next = glm::vec2(n.position.x, n.position.z) + forward * n.speed * dt * std::max(0.0f, glm::dot(forward, to));
            next = world.ResolveCircle(next, Npc::kRadius, n.position.y, Npc::kHeight, 0.4f);
            const glm::vec2 player(m_player.position.x, m_player.position.z);
            if (glm::distance(next, player) < Npc::kRadius * 2.0f) next = glm::vec2(n.position.x, n.position.z);
            if (glm::distance(next, glm::vec2(n.home.x, n.home.z)) > Npc::kWanderRadius + 0.5f) next = glm::vec2(n.position.x, n.position.z);
            n.position = glm::vec3(next.x, world.GroundHeight(next.x, next.y, n.position.y + 0.4f, 0.4f), next.y);
            if ((n.wait -= dt) < -12.0f) n.walking = false; // stuck: give up on it
        }
        return;
    }
    if ((n.wait -= dt) > 0.0f) return;
    // Something new to do.
    const float choice = roll();
    if (n.wanders && choice < 0.55f) {
        // Somewhere nearby they can walk to in a straight line.
        for (int attempt = 0; attempt < 6; ++attempt) {
            const float a = roll() * glm::two_pi<float>(), r = (0.3f + 0.7f * std::sqrt(roll())) * Npc::kWanderRadius;
            const glm::vec2 goal = glm::vec2(n.home.x, n.home.z) + glm::vec2(std::sin(a), std::cos(a)) * r;
            const glm::vec2 from(n.position.x, n.position.z);
            bool clear = true;
            for (int s = 1; s <= 6 && clear; ++s) {
                const glm::vec2 p = glm::mix(from, goal, static_cast<float>(s) / 6.0f);
                const float ground = world.GroundHeight(p.x, p.y, n.position.y + 0.4f, 0.4f);
                clear = std::abs(ground - n.home.y) < 0.6f && glm::distance(world.ResolveCircle(p, Npc::kRadius, ground, Npc::kHeight, 0.4f), p) < 0.02f;
            }
            if (clear) {
                n.heading = glm::vec3(goal.x, n.home.y, goal.y);
                n.walking = true;
                n.wait = 0.0f;
                return;
            }
        }
    }
    if (choice < 0.75f) { // glance about
        n.lookYaw = n.restingYaw + (roll() - 0.5f) * (n.wanders ? glm::two_pi<float>() : 1.4f);
        n.wait = 2.0f + roll() * 5.0f;
    } else if (choice < 0.9f && n.wanders) { // a word with the neighbours
        n.gesture = 2.0f + roll() * 3.0f;
        n.wait = n.gesture + 1.0f;
    } else { // back to how they usually stand
        n.lookYaw = n.restingYaw;
        n.wait = 3.0f + roll() * 6.0f;
    }
}

void MiravelleClient::FinishConversation(const Npc& npc)
{
    // Online the result comes back from the server, so give it a moment before giving up on a follow-up.
    m_followUpNpc = static_cast<int>(&npc - m_npcs.data());
    m_followUpUntil = m_time + 2.0f;
    m_followUpRead = game::DialogueFor(m_character, npc.id);
    if (PlayingOffline()) {
        game::Events events;
        game::FinishConversation(m_character, npc.id, events);
        ApplyGameEvents(events);
    } else {
        m_net.FinishTalk(npc.id); // the server answers with what happened
    }
}

void MiravelleClient::ToggleQuestJournal()
{
    m_questLogHintTime = -1.0f; // they've found it
    m_menuBar->Find("quests")->highlighted = false;
    if (m_journal->IsOpen()) {
        m_journal->Close();
        return;
    }
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_settingsWindow->Close();
    m_journal->Open(m_character.quests);
    MV_DEBUG("Quest Log opened");
}

void MiravelleClient::ToggleSettings()
{
    if (m_settingsWindow->IsOpen()) {
        m_settingsWindow->Close();
        return;
    }
    m_journal->Close();
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_settingsWindow->Open();
    MV_DEBUG("Settings opened");
}

void MiravelleClient::ApplySettings()
{
    Window& window = GetWindow();
    window.SetFullscreen(m_settings.fullscreen);
    window.SetVSync(m_settings.vsync);
    m_music.Start(m_settings.musicVolume); // the first time, it starts; after that, just the volume
    m_sounds.Start(m_settings.soundVolume);
    m_orbitCamera.fovDegrees = m_settings.fieldOfView;
    m_orbitCamera.mouseSensitivity = 0.15f * m_settings.mouseSensitivity;
    if (!m_settings.rotateMinimap) {
        m_minimap->upDirection = {0.0f, 1.0f}; // north up
    }
}

void MiravelleClient::DrawQuestLogHint(int screenWidth, int screenHeight)
{
    // A card in the middle of the screen for new players: "Press [Q] or click the journal...",
    // with a trail of gold dots leading down to the Quest Log button. It stays until the Quest Log is
    // opened (or for half a minute), and the button keeps glowing after that.
    using namespace ui;
    constexpr float kDelay = 1.2f; // let the "Quest started" banner have its moment first
    constexpr float kHintSeconds = 30.0f;
    const float t = m_questLogHintTime - kDelay;
    if (m_questLogHintTime < 0.0f || t < 0.0f || t > kHintSeconds || !m_hintTitleFont || !m_hintFont || !m_keyFont) {
        return;
    }
    const float a = std::min(1.0f, t / 0.4f) * std::min(1.0f, (kHintSeconds - t) / 0.8f);
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);

    const std::string heading = "Your Quest Log";
    const std::string before = "Press", middle = "or click the journal in the corner";
    const std::string footer = "Your quests, and what to do next, are kept there.";
    const float keySize = m_hintFont->LineHeight() + 12.0f;
    const float lineWidth = m_hintFont->Measure(before) + 12.0f + keySize + 12.0f + m_hintFont->Measure(middle);
    const float width = std::max({lineWidth, m_hintTitleFont->Measure(heading), m_hudFont->Measure(footer)}) + 80.0f;
    const float height = m_hintTitleFont->LineHeight() + keySize + m_hudFont->LineHeight() + 92.0f;
    // A gentle rise and fall so it catches the eye.
    const float bob = std::sin(t * 2.5f) * 4.0f;
    const glm::vec2 min(w * 0.5f - width * 0.5f, h * 0.31f + bob);
    const glm::vec2 max = min + glm::vec2(width, height);

    m_canvas->Begin(screenWidth, screenHeight);

    // Gold dots running from the card to the button, flowing toward it.
    glm::vec2 buttonMin, buttonMax;
    if (m_menuBar->ButtonRect("quests", buttonMin, buttonMax)) {
        const glm::vec2 from(max.x - 30.0f, max.y);
        const glm::vec2 to((buttonMin.x + buttonMax.x) * 0.5f, buttonMin.y - 16.0f);
        const float length = glm::distance(from, to);
        const int dots = static_cast<int>(length / 22.0f);
        for (int i = 0; i < dots; ++i) {
            const float f = (static_cast<float>(i) + std::fmod(t * 1.5f, 1.0f)) / static_cast<float>(dots);
            const glm::vec2 mid(to.x, from.y);
            const glm::vec2 p = (1.0f - f) * (1.0f - f) * from + 2.0f * (1.0f - f) * f * mid + f * f * to;
            const float r = 2.5f + 1.5f * f;
            m_canvas->Rect(p - r, p + r, WithAlpha(kAccent, a * (0.3f + 0.6f * f)), r);
        }
    }

    // The card: a dark panel with a soft gold glow behind it.
    const float glow = 0.5f + 0.5f * std::sin(t * 4.0f);
    m_canvas->Shadow(min, max, WithAlpha(kAccent, (0.12f + 0.1f * glow) * a), 16.0f, 24.0f);
    m_canvas->Shadow(min + glm::vec2(0.0f, 6.0f), max + glm::vec2(0.0f, 6.0f), WithAlpha(kShadow, a), 16.0f, 18.0f);
    m_canvas->Rect(min, max, WithAlpha(kPanelSolid, a), 16.0f, 1.0f, WithAlpha(kAccent, (0.35f + 0.3f * glow) * a));

    float y = min.y + 26.0f;
    TextCentred(*m_canvas, *m_hintTitleFont, {w * 0.5f, y + m_hintTitleFont->LineHeight() * 0.5f}, heading, WithAlpha(kText, a));
    y += m_hintTitleFont->LineHeight() + 6.0f;
    m_canvas->Rect({w * 0.5f - 14.0f, y}, {w * 0.5f + 14.0f, y + 2.0f}, WithAlpha(kAccent, a), 1.0f);
    y += 18.0f;

    float x = w * 0.5f - lineWidth * 0.5f;
    const float mid = y + keySize * 0.5f;
    x += TextMid(*m_canvas, *m_hintFont, x, mid, before, WithAlpha(kTextDim, a)) + 12.0f;
    // The Q key as a keycap, pulsing gently.
    const float press = glow * 2.0f;
    m_canvas->Rect({x, y + 3.0f}, {x + keySize, y + keySize + 3.0f}, WithAlpha(glm::vec4(0.0f, 0.0f, 0.0f, 0.5f), a), 8.0f);
    m_canvas->Rect({x, y + press * 0.5f}, {x + keySize, y + keySize + press * 0.5f}, WithAlpha(kAccent, a), 8.0f);
    TextCentred(*m_canvas, *m_keyFont, {x + keySize * 0.5f, mid + press * 0.5f}, "Q", WithAlpha(kOnAccent, a));
    x += keySize + 12.0f;
    TextMid(*m_canvas, *m_hintFont, x, mid, middle, WithAlpha(kTextDim, a));
    y += keySize + 16.0f;

    TextCentred(*m_canvas, *m_hudFont, {w * 0.5f, y + m_hudFont->LineHeight() * 0.5f}, footer, WithAlpha(kTextFaint, a));
    m_canvas->End();
}

void MiravelleClient::ShowBanner(std::string heading, std::string title, std::string detail)
{
    if (m_banners.empty()) {
        m_bannerTime = 0.0f;
    }
    m_banners.push_back({std::move(heading), std::move(title), std::move(detail)});
}

float MiravelleClient::ClockSpace() const
{
    return m_hudFont && m_land == Land::Mainland ? 24.0f + m_hudFont->LineHeight() : 0.0f;
}

void MiravelleClient::DrawClock(int screenWidth)
{
    using namespace ui;
    if (!m_hudFont || m_land != Land::Mainland) return; // the island keeps no time
    const float t = m_options.timeOfDay ? *m_options.timeOfDay : daynight::TimeOfDay();
    const int minutes = static_cast<int>(t * 24.0f * 60.0f) % (24 * 60);
    const int hour = minutes / 60;
    const std::string text = std::format("{}:{:02} {}", hour % 12 == 0 ? 12 : hour % 12, minutes % 60, hour < 12 ? "AM" : "PM");
    const bool day = hour >= 6 && hour < 18;

    // A small panel centred under the minimap: the sun or moon alongside the time.
    const float cx = (m_minimap->ScreenMin(screenWidth).x + m_minimap->ScreenMax(screenWidth).x) * 0.5f;
    const float top = m_minimap->ScreenMax(screenWidth).y + 5.0f;
    const float width = std::max(m_hudFont->Measure("12:00 PM"), m_hudFont->Measure(text)) + 54.0f;
    const float height = m_hudFont->LineHeight() + 19.0f;
    const glm::vec2 min(cx - width * 0.5f, top), max(cx + width * 0.5f, top + height);
    Panel(*m_canvas, min, max, 1.0f, 12.0f);
    const glm::vec2 icon(min.x + 21.0f, top + height * 0.5f);
    if (day) {
        const glm::vec4 gold{1.0f, 0.8f, 0.28f, 1.0f};
        for (int i = 0; i < 8; ++i) { // rays
            const float a = static_cast<float>(i) * 0.7854f + m_time * 0.3f;
            const glm::vec2 p = icon + glm::vec2(std::cos(a), std::sin(a)) * 10.5f;
            m_canvas->Rect(p - 1.8f, p + 1.8f, gold, 1.8f);
        }
        m_canvas->Rect(icon - 6.5f, icon + 6.5f, gold, 6.5f);
    } else {
        // A crescent: a pale disc with a panel-coloured disc over one side.
        m_canvas->Rect(icon - 8.0f, icon + 8.0f, {0.86f, 0.88f, 1.0f, 1.0f}, 8.0f);
        const glm::vec2 bite = icon + glm::vec2(4.5f, -3.0f);
        m_canvas->Rect(bite - 7.5f, bite + 7.5f, glm::vec4(glm::vec3(kPanel), 1.0f), 7.5f);
    }
    TextCentred(*m_canvas, *m_hudFont, {cx + 14.0f, top + height * 0.5f}, text, kText);
}

void MiravelleClient::DrawExperienceBar(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_hudFont || !m_bannerFont) {
        return;
    }
    // A hairline bar along the bottom of the screen, left of the menu bar, with the level in a small pill.
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float right = (m_menuBar->BarMin().x > 0.0f ? m_menuBar->BarMin().x : w - 260.0f) - 18.0f;
    const std::string level = std::to_string(m_character.experience.Level());
    const glm::vec2 pillMin(18.0f, h - 18.0f - 30.0f);
    const glm::vec2 pillMax(pillMin.x + std::max(30.0f, m_bannerFont->Measure("Lv " + level) + 22.0f), h - 18.0f);
    const float cy = (pillMin.y + pillMax.y) * 0.5f;
    const glm::vec2 barMin(pillMax.x + 14.0f, cy - 4.5f), barMax(right, cy + 4.5f);

    const int shownLevel = static_cast<int>(m_xpBarShown);
    const float fill = m_character.experience.IsMaxLevel() && shownLevel >= experience::kMaxLevel ? 1.0f : m_xpBarShown - static_cast<float>(shownLevel);

    m_canvas->Begin(screenWidth, screenHeight);
    m_canvas->Shadow(barMin, barMax + glm::vec2(0.0f, 3.0f), kShadow, 3.0f, 8.0f);
    m_canvas->Rect(barMin - 2.0f, barMax + 2.0f, kPanelSolid, 6.0f, 1.0f, kBorderStrong);
    ProgressBar(*m_canvas, barMin, barMax, fill, kStar);
    for (int i = 1; i < 10; ++i) {
        const float tx = barMin.x + (barMax.x - barMin.x) * i / 10.0f;
        Stud(*m_canvas, {tx, cy}, i == 5 ? 6.0f : 3.0f, fill * 10.0f >= i ? kOnAccent : kGold);
    }
    Stud(*m_canvas, {barMax.x + 3.0f, cy}, 6.0f);
    if (fill > 0.0f) {
        // A soft glow at the leading edge.
        const float x = barMin.x + (barMax.x - barMin.x) * std::clamp(fill, 0.0f, 1.0f);
        m_canvas->Shadow({x - 3.0f, barMin.y}, {x, barMax.y}, WithAlpha(kAccent, 0.55f), 2.0f, 8.0f);
    }
    // The level pill.
    m_canvas->Shadow(pillMin, pillMax, kShadow, 15.0f, 10.0f);
    m_canvas->Rect(pillMin, pillMax, kPanelSolid, 15.0f, 1.5f, kGold);
    m_canvas->Rect(pillMin + 3.0f, pillMax - 3.0f, {0, 0, 0, 0}, 12.0f, 1.0f, WithAlpha(kGold, 0.35f));
    const float lvW = m_hudFont->Measure("Lv ");
    const float numW = m_bannerFont->Measure(level);
    const float tx = (pillMin.x + pillMax.x - lvW - numW) * 0.5f;
    TextMid(*m_canvas, *m_hudFont, tx, cy, "Lv", kTextFaint);
    TextMid(*m_canvas, *m_bannerFont, tx + lvW, cy, level, kAccent);

    // Hovering the bar shows the numbers.
    const glm::vec2 mouse = CursorPixels();
    if (mouse.x >= pillMin.x && mouse.x <= barMax.x && mouse.y >= pillMin.y - 6.0f && mouse.y <= h) {
        const std::string text = m_character.experience.IsMaxLevel()
            ? std::format("Level {}  \xC2\xB7  {} XP", m_character.experience.Level(), m_character.experience.Total())
            : std::format("Level {}  \xC2\xB7  {} / {} XP  \xC2\xB7  {} to level {}", m_character.experience.Level(), m_character.experience.IntoLevel(),
                  m_character.experience.LevelSize(), m_character.experience.LevelSize() - m_character.experience.IntoLevel(), m_character.experience.Level() + 1);
        const float tw = m_hudFont->Measure(text);
        const glm::vec2 at(std::clamp(mouse.x - tw * 0.5f, 12.0f, w - tw - 12.0f), pillMin.y - 16.0f - m_hudFont->LineHeight());
        const glm::vec2 tMin = at - glm::vec2(12.0f, 7.0f), tMax = at + glm::vec2(tw + 12.0f, m_hudFont->LineHeight() + 7.0f);
        m_canvas->Shadow(tMin, tMax, kShadow, 8.0f, 10.0f);
        m_canvas->Rect(tMin, tMax, kPanelSolid, 8.0f, 1.0f, kBorderStrong);
        m_canvas->Text(*m_hudFont, at, text, kText);
    }
    m_canvas->End();
}

void MiravelleClient::DrawQuestHud(int screenWidth, int screenHeight)
{
    using namespace ui;
    if (!m_hudFont || !m_bannerFont || !m_bannerTitleFont) {
        return;
    }
    m_canvas->Begin(screenWidth, screenHeight);

    // Tracker in the top left: each active quest and what to do next, on a soft dark card with a gold edge.
    glm::vec2 at(54.0f, 30.0f);
    for (const Quest& q : m_character.quests.All()) {
        if (q.stage != QuestStage::Active || !m_settings.showQuestTracker) {
            continue;
        }
        const std::string objective = game::TrackedObjective(m_character, q.id);
        const float w = std::max(m_bannerFont->Measure(q.title), m_hudFont->Measure(objective));
        const float h = m_bannerFont->LineHeight() + m_hudFont->LineHeight() + 4.0f;
        const glm::vec2 cMin = at - glm::vec2(36.0f, 12.0f), cMax = at + glm::vec2(w + 16.0f, h + 12.0f);
        m_canvas->Shadow(cMin, cMax, WithAlpha(kShadow, 0.6f), 10.0f, 12.0f);
        m_canvas->Gradient(cMin, cMax, kPanelSolid, WithAlpha(kPanel, 0.78f), 7.0f, true);
        const glm::vec2 point(cMin.x + 18.0f, at.y + m_bannerFont->LineHeight() * 0.5f);
        Stud(*m_canvas, point, 8.0f, kStar);
        m_canvas->Line(point + glm::vec2(0, 11), {point.x, cMax.y - 12.0f}, 1.0f, kBorderStrong);
        m_canvas->Text(*m_bannerFont, at, q.title, kAccent);
        m_canvas->Text(*m_hudFont, at + glm::vec2(0.0f, m_bannerFont->LineHeight() + 4.0f), objective, kTextDim);
        at.y += h + 32.0f;
    }

    // "Quest started" / "Quest complete" / "Level up" across the upper middle of the screen, fading out.
    constexpr float kBannerSeconds = 4.0f;
    if (!m_banners.empty()) {
        const Banner& banner = m_banners.front();
        const float fadeIn = std::min(1.0f, m_bannerTime / 0.3f);
        const float fadeOut = std::min(1.0f, (kBannerSeconds - m_bannerTime) / 0.8f);
        const float a = fadeIn * fadeOut;
        const float rise = (1.0f - fadeIn) * 10.0f;
        const float cx = static_cast<float>(screenWidth) * 0.5f;
        const float y = static_cast<float>(screenHeight) * 0.2f + rise;
        // A wide, soft dark band behind the words so they read over any sky.
        const float tw = m_bannerTitleFont->Measure(banner.title);
        const float bandH = m_bannerFont->LineHeight() + m_bannerTitleFont->LineHeight() + (banner.detail.empty() ? 0.0f : m_hudFont->LineHeight() + 10.0f) + 30.0f;
        m_canvas->Shadow({cx - tw * 0.5f - 40.0f, y - 6.0f}, {cx + tw * 0.5f + 40.0f, y + bandH - 18.0f}, {0.0f, 0.0f, 0.0f, 0.35f * a}, 30.0f, 50.0f);
        std::string heading = banner.heading;
        for (char& ch : heading) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
        TextCentred(*m_canvas, *m_bannerFont, {cx, y + m_bannerFont->LineHeight() * 0.5f}, heading, WithAlpha(kAccent, a));
        const float titleY = y + m_bannerFont->LineHeight() + 6.0f;
        m_canvas->TextHalo(*m_bannerTitleFont, {cx - tw * 0.5f, titleY}, banner.title, WithAlpha(kText, a), {0.0f, 0.0f, 0.0f, 0.5f * a}, 2.0f);
        const float ruleY = titleY + m_bannerTitleFont->LineHeight() + 6.0f;
        const float ruleW = std::min(tw * 0.5f, 120.0f) * std::min(1.0f, m_bannerTime / 0.6f);
        m_canvas->Rect({cx - ruleW * 0.5f, ruleY}, {cx + ruleW * 0.5f, ruleY + 1.5f}, WithAlpha(kAccent, 0.8f * a), 1.0f);
        if (!banner.detail.empty()) {
            const float dw = m_hudFont->Measure(banner.detail);
            m_canvas->TextHalo(*m_hudFont, {cx - dw * 0.5f, ruleY + 10.0f}, banner.detail, WithAlpha(kTextDim, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 1.2f);
        }
    }

    // Quest progress ("Collected 2/4 Stone"), lower than the banners so both can show: pops in, then fades.
    constexpr float kProgressSeconds = 2.6f;
    if (!m_progressText.empty() && m_progressTime < kProgressSeconds) {
        const float a = std::min({1.0f, m_progressTime / 0.12f, (kProgressSeconds - m_progressTime) / 0.7f});
        const float pop = 1.0f + 0.25f * std::max(0.0f, 1.0f - m_progressTime / 0.2f);
        const float cx = static_cast<float>(screenWidth) * 0.5f;
        const float y = static_cast<float>(screenHeight) * 0.34f - 8.0f * std::min(1.0f, m_progressTime / 0.3f);
        // Done with that objective: in gold; still counting: in white.
        const auto slash = m_progressText.rfind('/');
        bool done = false;
        if (slash != std::string::npos) {
            const auto start = m_progressText.rfind(' ', slash);
            const std::string have = m_progressText.substr(start == std::string::npos ? 0 : start + 1, slash - (start == std::string::npos ? 0 : start + 1));
            const std::string need = m_progressText.substr(slash + 1, m_progressText.find(' ', slash) - slash - 1);
            done = !have.empty() && have == need;
        }
        const float tw = m_bannerTitleFont->Measure(m_progressText) * pop;
        m_canvas->Shadow({cx - tw * 0.5f - 30.0f, y - 4.0f}, {cx + tw * 0.5f + 30.0f, y + m_bannerTitleFont->LineHeight() + 4.0f}, {0.0f, 0.0f, 0.0f, 0.3f * a}, 24.0f, 40.0f);
        m_canvas->TextHalo(*m_bannerTitleFont, {cx - tw * 0.5f, y}, m_progressText, WithAlpha(done ? kAccent : kText, a), {0.0f, 0.0f, 0.0f, 0.6f * a}, 2.0f);
    }
    m_canvas->End();
}

void MiravelleClient::DrawNpcLabels(int screenWidth, int screenHeight)
{
    if (!m_hudFont) {
        return;
    }
    const bool modal = m_reportWindow->IsOpen() || m_staffWindow->IsOpen();
    const int hovered = (modal || GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) || m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) ||
                          m_bagWindow->Contains(CursorPixels()) || m_skillsWindow->Contains(CursorPixels()))
        ? -1
        : PickNpc(CursorPixels());
    const bool overUi = modal || GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) ||
                        m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) || m_bagWindow->Contains(CursorPixels()) ||
                        m_skillsWindow->Contains(CursorPixels());
    const int hoveredTree = hovered < 0 && !overUi ? PickTree(CursorPixels()) : -1;
    UpdateCursor(overUi, hovered >= 0);
    const std::uint32_t hoveredCreature = hovered < 0 ? m_hoveredCreature : 0;
    const std::uint32_t hoveredCorpse = hovered < 0 && hoveredCreature == 0 ? m_hoveredCorpse : 0;
    const int hoveredGate = hovered < 0 && hoveredTree < 0 && hoveredCreature == 0 && !overUi ? PickGate(CursorPixels()) : -1;
    const std::uint32_t hoveredItem = hovered < 0 && hoveredCreature == 0 && !overUi ? PickGroundItem(CursorPixels()) : 0;
    const game::GroundItem* hoveredGround = hoveredItem ? m_ground.Find(hoveredItem) : nullptr;
    const bool hoveredSmelter = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !overUi && PickSmelter(CursorPixels());
    const bool hoveredWater = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !hoveredSmelter && !overUi && PickWater(CursorPixels()).has_value();
    const bool hoveredFire = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !hoveredSmelter && !hoveredWater && !overUi && PickFire(CursorPixels());
    const game::Examinable* hoveredThing = hovered < 0 && hoveredCreature == 0 && !hoveredGround && !overUi ? PickExaminable(CursorPixels()) : nullptr;
    m_canvas->Begin(screenWidth, screenHeight);
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        const Npc& n = m_npcs[static_cast<std::size_t>(i)];
        if (glm::distance(n.position, m_player.position) > 35.0f || !game::NpcPresent(m_character, n.id)) {
            continue;
        }
        // Name above their head, in yellow.
        const glm::vec4 clip = m_lastViewProj * glm::vec4(n.position + glm::vec3(0.0f, n.Height() + 0.35f, 0.0f), 1.0f);
        if (clip.w <= 0.1f) {
            continue;
        }
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float w = m_hudFont->Measure(n.name);
        const glm::vec4 color = i == hovered ? ui::kText : ui::kAccent;
        // Only for whoever is under the cursor.
        if (m_settings.showNames && i == hovered) {
            m_canvas->TextHalo(*m_hudFont, {p.x - w * 0.5f, p.y - m_hudFont->LineHeight()}, n.name, color, {0.0f, 0.0f, 0.0f, 0.75f}, 1.6f);
        }
        // Quest marker above the name, bobbing gently.
        if (const std::string marker = game::QuestMarkerFor(m_character, n.id); !marker.empty() && m_bannerTitleFont) {
            const float mw = m_bannerTitleFont->Measure(marker);
            const float bob = std::sin(m_time * 3.0f) * 3.0f;
            m_canvas->TextHalo(*m_bannerTitleFont, {p.x - mw * 0.5f, p.y - m_hudFont->LineHeight() - m_bannerTitleFont->LineHeight() + bob}, marker,
                ui::kAccent, {0.0f, 0.0f, 0.0f, 0.75f}, 2.0f);
        }
    }
    // "Talk to Kyron" (or "Chop down Tree") beside the cursor while hovering someone or something.
    std::string creatureName;
    if (hoveredCreature != 0 || hoveredCorpse != 0) {
        const game::CreatureDef* def = game::GetContent().FindCreature(m_creatureViews.at(hoveredCreature != 0 ? hoveredCreature : hoveredCorpse).kind);
        creatureName = def ? def->name : "creature";
    }
    std::string groundName;
    if (hoveredGround) {
        const ItemDef* def = FindItem(hoveredGround->item);
        groundName = def ? def->name : hoveredGround->item;
        if (hoveredGround->count > 1) groundName = std::to_string(hoveredGround->count) + " " + groundName;
    }
    if (hovered >= 0 || hoveredTree >= 0 || hoveredGate >= 0 || hoveredCreature != 0 || hoveredCorpse != 0 || hoveredGround || hoveredSmelter || hoveredWater || hoveredFire || hoveredThing) {
        const std::string text = hovered >= 0       ? "Talk to " + m_npcs[static_cast<std::size_t>(hovered)].name
                                 : hoveredCreature != 0 ? "Attack " + creatureName
                                 : hoveredCorpse != 0 ? "Loot " + creatureName
                                 : hoveredGround ? "Pick up " + groundName
                                 : hoveredSmelter ? std::string("Smelt Stone")
                                 : hoveredWater ? std::string("Fish")
                                 : hoveredFire ? std::string("Cook")
                                 : hoveredThing ? "Examine " + hoveredThing->name
                                 : hoveredTree >= 0 ? std::string(IsRock(hoveredTree) ? "Mine Rock" : "Chop down Tree")
                                 : m_gates.IsOpen(static_cast<std::size_t>(hoveredGate)) ? std::string("Close Gate")
                                                                                          : std::string("Open Gate");
        const glm::vec2 at = CursorPixels() + glm::vec2(18.0f, 14.0f);
        const float w = m_hudFont->Measure(text);
        const glm::vec2 tMin = at - glm::vec2(10.0f, 5.0f), tMax = at + glm::vec2(w + 10.0f, m_hudFont->LineHeight() + 5.0f);
        m_canvas->Shadow(tMin, tMax, ui::kShadow, 7.0f, 8.0f);
        m_canvas->Rect(tMin, tMax, ui::kPanelSolid, 7.0f, 1.0f, ui::kBorderStrong);
        m_canvas->Text(*m_hudFont, at, text, ui::kText);
    }
    m_canvas->End();
}

void MiravelleClient::SetDestination(const glm::vec3& point, bool showMarker)
{
    const bool planning = m_planning;
    m_destination = point;
    if (showMarker) {
        m_clickMarker.Show(point, *m_scene->collision);
        m_holdTimer = 0.0f;
    }
    if (planning && !showMarker) {
        // Still looking for the way. Steering, let it finish, or a hard search would start over for ever.
        if (!m_holdingMove && glm::distance(point, m_plannedFor) > 0.05f) PlanRoute();
        return;
    }
    // While steering with the button held, only re-plan when the target has moved a fair bit.
    if (showMarker || m_route.empty() || (m_replanTimer > 0.2f && glm::distance(point, m_plannedFor) > 1.0f)) {
        m_replans = 0;
        PlanRoute();
    }
}

void MiravelleClient::PlanRoute()
{
    m_route.clear();
    m_replanTimer = 0.0f;
    m_stuckTimer = 0.0f;
    m_stuckCheckPosition = {m_player.position.x, m_player.position.z};
    if (!m_destination) {
        m_pathfinder->Cancel();
        m_planning = false;
        return;
    }
    m_plannedFor = *m_destination;
    m_planDistance = glm::distance(glm::vec2(m_player.position.x, m_player.position.z), glm::vec2(m_destination->x, m_destination->z));
    m_planMilliseconds = 0.0;
    m_pathfinder->Begin(m_player.position, *m_destination);
    m_planning = true;
    ContinuePlanning(8.0); // nearly always enough
}

void MiravelleClient::ContinuePlanning(double milliseconds)
{
    if (!m_planning) return;
    if (!m_destination) { // called off
        m_pathfinder->Cancel();
        m_planning = false;
        return;
    }
    const Uint64 start = SDL_GetPerformanceCounter();
    const auto spent = [start] {
        return static_cast<double>(SDL_GetPerformanceCounter() - start) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    };
    bool done = false;
    do {
        done = m_pathfinder->Advance(64);
    } while (!done && spent() < milliseconds);
    if (!done) {
        m_planMilliseconds += spent();
        return;
    }
    m_planning = false;
    const Pathfinder::Result result = m_pathfinder->TakeResult();
    m_route.assign(result.waypoints.begin(), result.waypoints.end());
    m_routeReachesGoal = result.reachedGoal;
    if (!result.reachedGoal) {
        MV_DEBUG("Couldn't reach {:.1f}, {:.1f}, {:.1f} from {:.1f}, {:.1f}, {:.1f}; going to {:.1f}, {:.1f} instead", m_destination->x, m_destination->y, m_destination->z,
            m_player.position.x, m_player.position.y, m_player.position.z,
            m_route.empty() ? m_player.position.x : m_route.back().x, m_route.empty() ? m_player.position.z : m_route.back().z);
    }
    MV_DEBUG("Route: {} waypoints{} ({:.1f} ms)", m_route.size(), result.reachedGoal ? "" : ", goal unreachable",
        m_planMilliseconds + spent());
}

bool MiravelleClient::MoveToCursor(bool showMarker)
{
    const glm::vec2 pixel = CursorPixels();
    Window& window = GetWindow();

    // Clicking the minimap walks toward that spot on the map.
    if (auto onMap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {m_player.position.x, m_player.position.z})) {
        const glm::vec2 t = *onMap;
        InterruptActivities(game::ActivityChange::Navigate);
        m_talkTarget = -1;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), showMarker);
        return true;
    }
    if (showMarker) { // a fresh click (not steering with the button held) can pick an NPC
        if (const std::uint32_t creature = PickCreature(pixel, false); creature != 0) {
            SelectCreature(creature); // just looking: right click attacks
            return true;
        }
        if (const int npc = PickNpc(pixel); npc >= 0) {
            SelectNpc(npc); // just looking: right click talks
            return true;
        }
        if (const std::uint32_t player = PickPlayer(pixel); player != 0) {
            SelectPlayer(player);
            return true;
        }
        if (PickSmelter(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoSmelt();
            return true;
        }
        if (const auto water = PickWater(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoFish(*water);
            return true;
        }
        if (const game::Examinable* thing = PickExaminable(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoExamine(thing->id);
            return true;
        }
        if (PickFire(pixel)) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            m_pickUpTarget = 0;
            GoCook();
            return true;
        }
        if (const std::uint32_t item = PickGroundItem(pixel); item != 0) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            GoPickUp(item);
            return true;
        }
        if (const int tree = PickTree(pixel); tree >= 0) {
            m_talkTarget = -1;
            m_gateTarget = -1;
            GoChop(tree);
            return true;
        }
        if (const int gate = PickGate(pixel); gate >= 0) {
            m_talkTarget = -1;
            InterruptActivities(game::ActivityChange::Navigate);
            GoUseGate(gate);
            return true;
        }
    }
    m_gateTarget = -1;
    m_pickUpTarget = 0;
    InterruptActivities(game::ActivityChange::Navigate);
    m_examineTarget.clear();
    if (auto hit = PickWorld(pixel)) {
        if (showMarker) {
            MV_DEBUG("Clicked at {:.0f}, {:.0f} of {}x{}: the ground at {:.1f}, {:.1f}, {:.1f}; we're at {:.1f}, {:.1f}, {:.1f}", pixel.x, pixel.y, window.PixelWidth(),
                window.PixelHeight(), hit->x, hit->y, hit->z, m_player.position.x, m_player.position.y, m_player.position.z);
        }
        m_talkTarget = -1;
        SetDestination(*hit, showMarker);
        return true;
    }
    return false;
}

void MiravelleClient::UpdateWaypoint()
{
    // Reaching the waypoint clears it.
    constexpr float kArrivedDistance = 6.0f;
    if (const auto& waypoint = m_worldMap->GetWaypoint()) {
        if (glm::distance(waypoint->position, glm::vec2(m_player.position.x, m_player.position.z)) < kArrivedDistance) {
            MV_INFO("Reached waypoint: {}", waypoint->name);
            m_worldMap->ClearWaypoint();
        }
    }
    m_minimap->waypoint = m_worldMap->GetWaypoint();
    m_minimap->questMarkers.clear();
    for (const Npc& npc : m_npcs) {
        if (!game::NpcPresent(m_character, npc.id)) continue;
        const glm::vec2 at(npc.position.x, npc.position.z);
        if (const std::string marker = game::QuestMarkerFor(m_character, npc.id); !marker.empty()) {
            m_minimap->questMarkers.push_back({at, marker == "?"});
            continue;
        }
        // Whoever a quest under way is handed in to, shown greyed until it's ready.
        for (const game::QuestDef& q : game::GetContent().quests) {
            if (q.TurnsInTo(npc.id) && m_character.quests.Stage(q.id) == QuestStage::Active) {
                m_minimap->questMarkers.push_back({at, true, false});
                break;
            }
        }
    }
    // The ready ones first: the minimap shows only so many.
    std::stable_sort(m_minimap->questMarkers.begin(), m_minimap->questMarkers.end(),
        [](const MapQuestMarker& a, const MapQuestMarker& b) { return a.ready && !b.ready; });
    m_worldMap->SetQuestMarkers(m_minimap->questMarkers);
    // Where the objective each quest under way is waiting on is to be done.
    m_minimap->questAreas.clear();
    for (const game::QuestDef& q : game::GetContent().quests) {
        const Quest* quest = m_character.quests.Find(q.id);
        if (!quest || quest->stage != QuestStage::Active) continue;
        for (std::size_t i = 0; i < q.objectives.size() && i < quest->objectives.size(); ++i) {
            if (quest->objectives[i].done || q.objectives[i].type == game::ObjectiveDef::Type::TurnIn) continue;
            if (q.objectives[i].areaRadius > 0.0f) m_minimap->questAreas.push_back({q.objectives[i].areaCenter, q.objectives[i].areaRadius});
            break;
        }
    }
    m_worldMap->SetQuestAreas(m_minimap->questAreas);
    m_waypointMarker.Set(m_minimap->waypoint ? std::optional<glm::vec2>(m_minimap->waypoint->position) : std::nullopt, *m_scene->collision);
}

void MiravelleClient::DrawWaypointHud(int screenWidth)
{
    const auto& waypoint = m_minimap->waypoint;
    if (!waypoint || !m_hudFont) {
        return;
    }
    const float distance = glm::distance(waypoint->position, glm::vec2(m_player.position.x, m_player.position.z));
    const std::string text = std::format("{}  \xC2\xB7  {:.0f} m", waypoint->name, distance);
    const glm::vec2 mapMin = m_minimap->ScreenMin(screenWidth);
    const glm::vec2 mapMax = m_minimap->ScreenMax(screenWidth);
    const float width = std::min(m_hudFont->Measure(text), mapMax.x - mapMin.x + 30.0f);
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + ClockSpace() + 8.0f);

    m_canvas->Begin(screenWidth, GetWindow().PixelHeight());
    const glm::vec2 tMin = at - glm::vec2(12.0f, 5.0f), tMax = at + glm::vec2(width + 12.0f, m_hudFont->LineHeight() + 5.0f);
    m_canvas->Rect(tMin, tMax, ui::kPanel, (tMax.y - tMin.y) * 0.5f, 1.0f, ui::kBorder);
    m_canvas->TextFit(*m_hudFont, at, text, ui::kAccent, width + 1.0f);
    m_canvas->End();
}

void MiravelleClient::ToggleWorldMap()
{
    if (m_worldMap->IsOpen()) {
        m_worldMap->Close();
        MV_DEBUG("World map closed");
        return;
    }
    if (m_mode != CameraMode::Player) {
        return;
    }
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_worldMap->Open({m_player.position.x, m_player.position.z});
    MV_DEBUG("World map opened");
}

void MiravelleClient::OnEvent(const SDL_Event& event)
{
    Window& window = GetWindow();
    // Before the world, the account screens take everything.
    if (m_inAccountScreens) {
        m_accountScreen->HandleEvent(event, CursorPixels());
        return;
    }
    if (WorldPaused()) {
        if ((event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_ESCAPE) ||
            (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT &&
                ui::Inside(CursorPixels(), m_returnMin, m_returnMax))) LogOutToCharacters();
        return;
    }
    // While the map is open it gets first say over input.
    if (m_worldMap->IsOpen() && m_worldMap->HandleEvent(event, window.PixelScale())) {
        return;
    }
    // The power menu: a choice, or a click anywhere else puts it away. Esc does too.
    if (m_logoutMenu->IsOpen()) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && m_menuBar->ButtonAt(CursorPixels()) != "logout") {
            const bool onMenu = m_logoutMenu->Contains(CursorPixels());
            switch (m_logoutMenu->HandleClick(CursorPixels())) {
            case LogoutMenu::Choice::LogOut: LogOutToCharacters(); return;
            case LogoutMenu::Choice::Exit: RequestQuit(); return;
            case LogoutMenu::Choice::None: break;
            }
            if (onMenu) return;
        } else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_logoutMenu->Close();
            return;
        }
    }
    // The report windows sit over everything: they take the keyboard and mouse (the menu bar still works).
    if (m_reportWindow->IsOpen() || m_staffWindow->IsOpen()) {
        const bool onMenu = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && m_menuBar->Contains(CursorPixels());
        if (!onMenu) {
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
                m_reportWindow->HandleClick(CursorPixels());
                m_staffWindow->HandleClick(CursorPixels());
            } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                m_staffWindow->HandleWheel(CursorPixels(), event.wheel.y);
            } else if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP || event.type == SDL_EVENT_TEXT_INPUT) {
                m_reportWindow->HandleEvent(event);
                m_staffWindow->HandleEvent(event);
            } else if (event.type != SDL_EVENT_MOUSE_BUTTON_UP && event.type != SDL_EVENT_WINDOW_FOCUS_LOST) {
                return;
            }
            if (event.type != SDL_EVENT_MOUSE_BUTTON_UP && event.type != SDL_EVENT_WINDOW_FOCUS_LOST) return;
        }
    }
    // While typing in the chat box, the keyboard is all its own; Enter (once Speak Up opens chat) starts typing.
    if (m_chat->IsTyping()) {
        if (m_chat->HandleEvent(event)) return;
    } else if (event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_SLASH ||
                                                       event.key.key == SDLK_KP_DIVIDE) &&
               !event.key.repeat && CanOpenChat() && !m_dialogue->IsOpen() && m_mode == CameraMode::Player) {
        // / opens it ready for a command (the key itself was pressed before typing began, so put it in by hand).
        m_chat->Open(event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER ? "" : "/");
        return;
    }
    // Dialogue draws above the other panels. Its scroll and clicks belong to it first.
    if (!m_worldMap->IsOpen() && m_dialogue->Contains(CursorPixels())) {
        if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            m_dialogue->Scroll(event.wheel.y);
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
            if (!m_dialogue->AskAt(CursorPixels())) m_dialogue->Advance();
            return;
        }
    }
    // The menu bar in the corner.
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && !m_worldMap->IsOpen() &&
        m_menuBar->Contains(CursorPixels())) {
        const std::string button = m_menuBar->ButtonAt(CursorPixels());
        if (button != "report") m_reportWindow->Close();
        if (button != "staff") m_staffWindow->Close();
        if (button == "logout") {
            if (m_logoutMenu->IsOpen()) {
                m_logoutMenu->Close();
            } else if (glm::vec2 bMin, bMax; m_menuBar->ButtonRect("logout", bMin, bMax)) {
                m_logoutMenu->Open(bMin, bMax);
            }
            return;
        }
        m_logoutMenu->Close();
        if (button == "report") {
            ToggleReportWindow();
        } else if (button == "staff") {
            ToggleStaffReports();
        } else if (button == "quests") {
            ToggleQuestJournal();
        } else if (button == "bag") {
            ToggleBag();
        } else if (button == "skills") {
            ToggleSkills();
        } else if (button == "character") {
            ToggleCharacter();
        } else if (button == "settings") {
            ToggleSettings();
        }
        return;
    }
    // The Settings window takes clicks and drags on itself, and Esc closes it.
    if (m_settingsWindow->IsOpen()) {
        const bool used = m_settingsWindow->HandleEvent(event, CursorPixels(), m_settings);
        if (m_settingsWindow->TakeChanged()) {
            ApplySettings();
            m_settings.Save(m_settingsPath);
        }
        if (used) {
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_settingsWindow->Close();
            return;
        }
    }
    // The Bag and Skills panels take clicks on themselves.
    if (!m_worldMap->IsOpen() && !m_journal->IsOpen() && HandleSidePanelEvent(event)) {
        return;
    }
    // The Quest Log takes clicks on itself, and Esc closes it.
    if (m_journal->IsOpen()) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && m_journal->HandleClick(CursorPixels(), m_character.quests)) {
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_WHEEL && m_journal->Contains(CursorPixels())) {
            m_journal->HandleWheel(CursorPixels(), event.wheel.y);
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            if (!m_journal->CancelConfirm()) m_journal->Close(); // Esc first puts away "are you sure?"
            return;
        }
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            m_rightDownPixel = CursorPixels(); // a click (not a drag) attacks whatever is under it
            m_rightDragged = 0.0f;
            window.SetMouseCaptured(true); // turn the camera while held
            m_snappingNorth = false;
        } else if (event.button.button == SDL_BUTTON_LEFT && m_mode == CameraMode::Player) {
            const glm::vec2 pixel = CursorPixels();
            if (const int slot = ActionSlotAt(pixel); slot >= 0) {
                CastSlot(slot);
                break;
            }
            if (m_minimap->HitsNorthMarker(pixel, window.PixelWidth(), window.PixelHeight())) {
                m_snappingNorth = true; // the compass: turn the camera to face north
                break;
            }
            const bool onMinimap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {}).has_value();
            // Clicking a person or creature only selects them: it shouldn't then steer us toward the cursor while held.
            const bool selecting = !onMinimap && (PickCreature(pixel, false) != 0 || PickNpc(pixel) >= 0 || PickPlayer(pixel) != 0);
            if (MoveToCursor(true)) {
                m_holdingMove = !onMinimap && !selecting && m_talkTarget < 0 && m_talkingTo < 0 && m_chopTarget < 0 && m_choppingTree < 0 && m_gateTarget < 0 && m_pickUpTarget == 0 && !m_smeltTarget && !m_smelting && !m_fishTarget && !m_fishing && !m_cookTarget && !m_cooking && m_examineTarget.empty() && m_attackTarget == 0;
                // Clicking away from the person you're talking to ends the conversation.
                if (m_talkingTo >= 0 && m_destination) {
                    m_dialogue->Close();
                    m_talkingTo = -1;
                }
            }
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            window.SetMouseCaptured(false);
            if (m_rightDragged >= 0.0f && m_rightDragged < 6.0f && m_mode == CameraMode::Player && !m_dialogue->Contains(m_rightDownPixel) && !m_menuBar->Contains(m_rightDownPixel)) {
                if (const std::uint32_t creature = PickCreature(m_rightDownPixel, true); creature != 0) {
                    AttackCreature(creature);
                } else if (const std::uint32_t corpse = PickCreature(m_rightDownPixel, false);
                           corpse != 0 && (m_creatureViews.at(corpse).flags & net::kCreatureLootable)) {
                    m_lootClickPixel = m_rightDownPixel;
                    LootCorpse(corpse);
                } else if (const int npc = PickNpc(m_rightDownPixel); npc >= 0) {
                    SelectNpc(npc);
                    InterruptActivities(game::ActivityChange::Navigate);
                    m_gateTarget = -1;
                    TalkTo(npc);
                }
            }
        } else if (event.button.button == SDL_BUTTON_LEFT) {
            m_holdingMove = false;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (window.IsMouseCaptured()) {
            m_rightDragged += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
            if (m_mode == CameraMode::Fly) {
                m_flyCamera.Look(event.motion.xrel, event.motion.yrel);
            } else {
                m_orbitCamera.Look(event.motion.xrel, m_settings.invertTilt ? -event.motion.yrel : event.motion.yrel);
            }
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (m_mode == CameraMode::Player) {
            m_orbitCamera.Zoom(event.wheel.y);
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        // While someone is talking, Space or Enter moves the conversation on and Esc ends it.
        if (m_dialogue->IsOpen()) {
            if ((event.key.key == SDLK_SPACE || event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) && !event.key.repeat) {
                m_dialogue->Advance();
                break;
            }
            if (event.key.key == SDLK_ESCAPE) {
                m_dialogue->Close();
                break;
            }
        }
        if (event.key.key == SDLK_ESCAPE && !event.key.repeat) {
            // Esc closes whatever is open (handled above); with nothing open, it opens Settings.
            if (m_journal->IsOpen()) {
                m_journal->Close();
            } else if (m_bagWindow->IsOpen() || m_skillsWindow->IsOpen() || m_characterWindow->IsOpen() || m_bankWindow->IsOpen()) {
                m_bankWindow->Close();
                m_bagWindow->Close();
                m_skillsWindow->Close();
                m_characterWindow->Close();
            } else if ((m_selected != 0 || m_selectedNpc >= 0 || m_selectedPlayer != 0) && m_mode == CameraMode::Player) {
                m_selected = 0; // first Esc lets go of the target
                m_selectedNpc = -1;
                m_selectedPlayer = 0;
            } else if (m_mode == CameraMode::Player) {
                ToggleSettings();
            }
        } else if (event.key.key == SDLK_TAB && m_mode == CameraMode::Player) {
            CycleTarget((event.key.mod & SDL_KMOD_SHIFT) != 0);
        } else if (event.key.key >= SDLK_1 && event.key.key < SDLK_1 + kActionSlots && !event.key.repeat && m_mode == CameraMode::Player) {
            CastSlot(static_cast<int>(event.key.key - SDLK_1)); // the action bar
        } else if (event.key.key == SDLK_SPACE && !event.key.repeat) {
            m_jumpQueued = true;
        } else if (event.key.key == SDLK_M && !event.key.repeat) {
            if (m_journal->IsOpen()) {
                m_journal->Close();
            }
            ToggleWorldMap();
        } else if (event.key.key == SDLK_Q && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleQuestJournal();
        } else if (event.key.key == SDLK_B && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleBag();
        } else if (event.key.key == SDLK_K && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleSkills();
        } else if (event.key.key == SDLK_C && !event.key.repeat && m_mode == CameraMode::Player) {
            ToggleCharacter();
        } else if (event.key.key == SDLK_F1 && !event.key.repeat) {
            if (m_mode == CameraMode::Player) {
                m_mode = CameraMode::Fly;
                m_flyCamera = FlyCamera(m_orbitCamera.Position(), 90.0f, 0.0f);
                m_flyCamera.LookAt(m_player.position + glm::vec3(0, 1.6f, 0));
            } else {
                m_mode = CameraMode::Player;
            }
            MV_INFO("Camera mode: {}", m_mode == CameraMode::Fly ? "fly" : "player");
        }
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        window.SetMouseCaptured(false);
        m_holdingMove = false;
        break;
    default:
        break;
    }
}

bool MiravelleClient::CanOpenChat() const
{
    return game::CanChat(m_character) || m_characterRole == game::Role::Admin;
}

void MiravelleClient::UpdateChat()
{
    if (!CanOpenChat()) {
        if (m_chat->IsTyping()) m_chat->Close();
        return;
    }
    if (!m_chatIntroduced) {
        m_chatIntroduced = true;
        m_chat->AddLine("", game::OnMainland(m_character) ? "Press Enter to chat." : "Press Enter to chat. Everyone on the island hears what you say.",
            ChatBox::Kind::System, m_time);
    }
    if (!m_options.say.empty() && m_net.CanPlay() && m_time > 3.0f) {
        m_chat->Submit(std::exchange(m_options.say, {})); // as if typed, commands and all
    }
    std::optional<std::string> sent = m_chat->TakeSent();
    if (!sent) return;
    if (!PlayingOffline()) {
        m_net.Say(*sent); // the server sends it back to everyone, us included
        return;
    }
    // Offline there's nobody to hear it, but it still counts.
    const std::string text = game::CleanChat(*sent);
    if (text.empty()) return;
    if (text == "/weather" || text.starts_with("/weather ")) {
        m_chat->AddLine("", "Use --weather when starting offline. Admin commands require multiplayer.", ChatBox::Kind::System, m_time);
        return;
    }
    Hear(m_characterName.empty() ? "Traveller" : m_characterName, text);
    game::CreditChat(m_character);
}

void MiravelleClient::ToggleReportWindow()
{
    if (MenuBar::Button* b = m_menuBar->Find("report")) b->highlighted = false;
    if (m_reportWindow->IsOpen()) {
        m_reportWindow->Close();
        return;
    }
    if (!game::CanReport(m_character)) return;
    m_staffWindow->Close();
    m_journal->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) m_worldMap->Close();
    if (m_chat->IsTyping()) m_chat->Close();
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_reportWindow->Open();
    // Opening it is what Keeping the Peace asks for.
    if (PlayingOffline()) {
        game::CreditOpenReports(m_character);
    } else {
        m_net.OpenedReports();
    }
    MV_DEBUG("Report window opened");
}

void MiravelleClient::ToggleStaffReports()
{
    if (m_staffWindow->IsOpen()) {
        m_staffWindow->Close();
        return;
    }
    if (m_characterRole == game::Role::Player) return;
    m_reportWindow->Close();
    m_journal->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) m_worldMap->Close();
    if (m_chat->IsTyping()) m_chat->Close();
    GetWindow().SetMouseCaptured(false);
    m_holdingMove = false;
    m_staffWindow->Open();
    MV_DEBUG("Staff reports opened");
}

void MiravelleClient::UpdateReports()
{
    // The red ! appears with Keeping the Peace (glowing while the quest wants it opened); the staff button for Mods and Admins.
    if (game::CanReport(m_character) && !m_menuBar->Find("report")) {
        MenuBar::Button report{"report", "Report a Player", "", MenuBar::Icon::Report};
        report.highlighted = m_character.quests.Stage(game::kReportQuest) == QuestStage::Active;
        m_menuBar->Insert(report, "settings");
    } else if (!game::CanReport(m_character) && m_menuBar->Find("report")) {
        m_menuBar->Remove("report"); // the quest was abandoned
        m_reportWindow->Close();
    }
    const bool staff = m_characterRole != game::Role::Player;
    if (staff && !m_menuBar->Find("staff")) {
        m_menuBar->Insert({"staff", "Reports (staff)", "", MenuBar::Icon::Staff}, "settings");
    } else if (!staff && m_menuBar->Find("staff")) {
        m_menuBar->Remove("staff");
        m_staffWindow->Close();
    }

    // Staff see how many reports are open on the button, so fetch them once in the world (the server sends
    // the list again whenever a new report comes in).
    if (staff && !m_reportsFetched && (PlayingOffline() || m_net.Joined())) {
        m_reportsFetched = true;
        if (PlayingOffline()) {
            m_staffWindow->SetReports(m_offlineReports);
        } else {
            m_net.RequestReports();
        }
    }
    if (MenuBar::Button* b = m_menuBar->Find("staff")) {
        b->count = m_staffWindow->OpenCount();
        b->active = m_staffWindow->IsOpen();
    }

    if (std::optional<net::SubmitReport> report = m_reportWindow->TakeSubmitted()) {
        if (PlayingOffline()) {
            m_chat->AddLine("", "Reports go to the staff through the server, and you're playing offline.", ChatBox::Kind::Error, m_time);
        } else {
            m_net.SubmitReport(*report); // the server says how it went in the chat box
        }
    }
    if (m_staffWindow->TakeRefresh()) {
        if (PlayingOffline()) {
            m_staffWindow->SetReports(m_offlineReports);
        } else {
            m_net.RequestReports();
        }
    }
    if (std::optional<net::UpdateReport> update = m_staffWindow->TakeUpdate()) {
        if (PlayingOffline()) {
            for (net::ReportEntry& e : m_offlineReports) {
                if (e.id != update->id) continue;
                e.status = update->status;
                e.note = update->note;
                e.handledBy = m_characterName.empty() ? "Traveller" : m_characterName;
                e.updated = "just now";
            }
            m_staffWindow->SetReports(m_offlineReports);
            m_chat->AddLine("", "Report #" + std::to_string(update->id) + " saved.", ChatBox::Kind::System, m_time);
        } else {
            m_net.UpdateReport(*update); // the server saves it and sends the list again
        }
    }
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
    UpdateCreatures(deltaSeconds);
    UpdateSpellEffects(deltaSeconds);
    UpdateGates(deltaSeconds);
    UpdateGroundItems(deltaSeconds);
    UpdateExamining();
    // A selected person is let go once you've walked well away from them (or they've gone).
    if (m_selectedNpc >= 0 && m_selectedNpc < static_cast<int>(m_npcs.size())) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_selectedNpc)];
        if (glm::distance(n.position, m_player.position) > kNpcSelectRange || !game::NpcPresent(m_character, n.id)) m_selectedNpc = -1;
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

void MiravelleClient::UpdatePlayer(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);

    // Arrow keys orbit the camera: left/right turn, up/down tilt. (They pan the map while it's open, and move the caret while chatting.)
    if (!m_worldMap->IsOpen() && !m_chat->IsTyping()) {
        const float kTurnDegreesPerSecond = 110.0f * m_settings.turnSpeed;
        constexpr float kTiltDegreesPerSecond = 70.0f;
        float turn = 0.0f;
        float tilt = 0.0f;
        if (keys[SDL_SCANCODE_LEFT]) turn -= 1.0f;
        if (keys[SDL_SCANCODE_RIGHT]) turn += 1.0f;
        if (keys[SDL_SCANCODE_UP]) tilt += 1.0f;   // raise camera, look further down
        if (keys[SDL_SCANCODE_DOWN]) tilt -= 1.0f;
        if (turn != 0.0f) {
            m_snappingNorth = false; // steering by hand takes over
        }
        if (m_snappingNorth) {
            const float current = m_orbitCamera.YawRadians();
            const float delta = AngleDelta(current, glm::half_pi<float>()); // orbit yaw 90 faces +Z (north)
            if (std::abs(delta) < 0.002f) {
                m_orbitCamera.SetYawDegrees(90.0f);
                m_snappingNorth = false;
            } else {
                m_orbitCamera.SetYawDegrees(glm::degrees(current + delta * std::min(1.0f, deltaSeconds * 10.0f)));
            }
        }
        if (turn != 0.0f || tilt != 0.0f) {
            const float toPixels = deltaSeconds / m_orbitCamera.mouseSensitivity;
            m_orbitCamera.Look(turn * kTurnDegreesPerSecond * toPixels, tilt * kTiltDegreesPerSecond * toPixels * (m_settings.invertTilt ? -1.0f : 1.0f));
        }
    }

    // Holding the button steers continuously toward the cursor; refresh the ring now and then. Only while it really is
    // held: a release can go unseen (over a window, outside ours), and then we'd chase the cursor wherever it went.
    if (m_holdingMove && !(SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK)) m_holdingMove = false;
    if (m_holdingMove) {
        m_holdTimer += deltaSeconds;
        if (MoveToCursor(false) && m_holdTimer > 0.35f && glm::distance(*m_destination, m_clickMarker.Position()) > 1.5f) {
            m_clickMarker.Show(*m_destination, *m_scene->collision);
        }
    }

    m_replanTimer += deltaSeconds;
    ContinuePlanning(6.0);
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Follow the planned route one waypoint at a time.
    glm::vec2 direction(0.0f);
    float speedScale = 1.0f;
    while (!m_route.empty()) {
        const bool last = m_route.size() == 1;
        const glm::vec2 toWaypoint = glm::vec2(m_route.front().x, m_route.front().z) - here;
        const float distance = glm::length(toWaypoint);
        if (distance < (last ? kArriveDistance : 0.6f)) {
            m_route.pop_front();
            continue;
        }
        direction = toWaypoint / distance;
        if (last) {
            speedScale = std::min(1.0f, distance / 0.9f + 0.25f); // ease in on arrival
        }
        break;
    }
    if (m_route.empty() && m_destination && !m_holdingMove && !m_planning) {
        const float remaining = glm::distance(here, glm::vec2(m_destination->x, m_destination->z));
        if (!m_routeReachesGoal && remaining < m_planDistance - 3.0f) {
            PlanRoute(); // a long trip planned in stages: carry on from here
        } else {
            m_destination.reset(); // arrived (or as close as we can get)
        }
    }

    // Shoved off course or blocked by something the planner didn't expect: re-plan, then give up.
    if (!m_route.empty()) {
        m_stuckTimer += deltaSeconds;
        if (m_stuckTimer > 0.8f) {
            if (glm::distance(here, m_stuckCheckPosition) < 0.6f) {
                if (m_replans < 2) {
                    ++m_replans;
                    MV_DEBUG("Stuck; re-planning route");
                    PlanRoute();
                } else {
                    MV_DEBUG("Route blocked; stopping");
                    m_route.clear();
                    m_destination.reset();
                    direction = glm::vec2(0.0f);
                }
            }
            m_stuckCheckPosition = here;
            m_stuckTimer = 0.0f;
        }
    }

    MoveInput input;
    input.direction = direction * speedScale;
    input.speed = keys[SDL_SCANCODE_LSHIFT] ? kWalkSpeed : kRunSpeed;
    input.jump = m_jumpQueued;
    MovePlayer(input, deltaSeconds);

    // Turn the character smoothly toward the way it's moving.
    const float speed = glm::length(glm::vec2(m_player.velocity.x, m_player.velocity.z));
    if (glm::length(direction) > 0.1f) {
        const float target = std::atan2(direction.x, direction.y);
        m_playerYaw += AngleDelta(m_playerYaw, target) * std::min(1.0f, deltaSeconds * 12.0f);
    }
    m_playerModel.SetHoldingAxe(game::HoldingAxe(m_character));
    m_playerModel.SetHoldingPickaxe(game::HoldingPickaxe(m_character));
    m_playerModel.SetHoldingSword(m_character.gear.In(EquipSlot::MainHand) == "stone_sword");
    m_playerModel.SetSwingingSword(m_choppingTree < 0 && m_character.gear.In(EquipSlot::MainHand) == "stone_sword"); // fighting with it
    {
        const game::ShownGear gear = game::UnpackGear(game::PackGear(m_character));
        m_playerModel.SetWearing(gear.helmet, gear.platebody, gear.platelegs);
        m_playerModel.SetWearingCloak(gear.cloak);
        m_playerModel.SetNecroGear(gear.robes, gear.hood, gear.boneStaff);
    }
    m_playerModel.SetTalking(m_dialogue->IsOpen() && m_dialogue->Speaking() && m_dialogue->CurrentTag() == "you");
    m_playerModel.Animate(speed, m_player.grounded, deltaSeconds);
    // Each axe or pickaxe blow as it lands.
    if (m_playerModel.ChopsLanded() != m_chopsHeard) {
        if (m_choppingTree >= 0) m_sounds.Play(IsRock(m_choppingTree) ? Sound::Mine : Sound::Chop);
        m_chopsHeard = m_playerModel.ChopsLanded();
    }

    const glm::vec3 lookAt = PlayerDrawPosition() + glm::vec3(0.0f, 1.62f, 0.0f);
    m_orbitCamera.Update(lookAt, deltaSeconds, &tutorial::TerrainHeight);
    // Under a low roof (the mine) the camera stays inside: brought in to just short of the first wall or roof behind us.
    for (const auto& room : Shown().indoors) {
        const glm::vec2 d = glm::abs(glm::vec2(lookAt.x, lookAt.z) - room.center);
        if (!room.lowCeiling || d.x >= room.halfSize.x + 2.0f || d.y >= room.halfSize.y + 2.0f) continue;
        const glm::vec3 back = m_orbitCamera.Position() - lookAt;
        const float length = glm::length(back);
        glm::vec3 hit;
        float distance = 0.0f;
        if (length > 0.05f && m_scene->collision->Raycast(lookAt, back, length, hit, &distance)) {
            m_orbitCamera.PullIn(std::max(0.0f, distance - 0.35f));
        }
        break;
    }
}

void MiravelleClient::UpdateFlyCamera(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);
    glm::vec3 move(0.0f);
    if (keys[SDL_SCANCODE_W]) move.z += 1.0f;
    if (keys[SDL_SCANCODE_S]) move.z -= 1.0f;
    if (keys[SDL_SCANCODE_D]) move.x += 1.0f;
    if (keys[SDL_SCANCODE_A]) move.x -= 1.0f;
    if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) move.y += 1.0f;
    if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_Q]) move.y -= 1.0f;
    m_flyCamera.Move(move, keys[SDL_SCANCODE_LSHIFT] ? kFlyFastSpeed : kFlySpeed, deltaSeconds);
}

void MiravelleClient::OnRender()
{
    Window& window = GetWindow();
    RenderView view;
    view.width = window.PixelWidth();
    view.height = window.PixelHeight();
    view.ambientOcclusion = m_settings.ambientOcclusion;
    view.bloom = m_settings.bloom;
    view.outlines = m_settings.outlines;
    view.lightShafts = m_settings.lightShafts;

    // The first time this character sees Velthymyr burned, it has to be built: a few seconds behind a loading screen.
    if (WantedLand() == Land::Burned && !m_burnedScene) {
        if (++m_burnLoadingFrames > 2) {
            UpdateBurned(); // once the loading screen is up
            m_burnLoadingFrames = 0;
        }
        DrawBurnLoading(view.width, view.height);
        SaveShotIfDue(view.width, view.height);
        return;
    }
    UpdateBurned();
    {
        // Near Thornfield's burning farm, its own music takes over.
        const bool thornfield = m_land == Land::Mainland &&
                                glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kFarm) < mainland::kFarmRadius + 70.0f;
        // In the Dreadwood, and Dreadmere at its heart, the haunted waltz.
        const bool dreadwood = m_land == Land::Mainland &&
                               glm::distance(glm::vec2(m_player.position.x, m_player.position.z), mainland::kDreadwood) < mainland::kDreadwoodRadius;
        m_music.SetPiece(m_land == Land::Burned ? Music::Piece::Burned
                         : dreadwood            ? Music::Piece::Dreadwood
                         : thornfield           ? Music::Piece::Thornfield
                         : m_land == Land::Mainland ? Music::Piece::Mainland
                                                    : Music::Piece::Velthymyr);
    }
    TutorialCastleScene& scene = Shown();
    std::vector<DrawItem> items;
    items.push_back({&scene.mesh, glm::mat4(1.0f)});

    if (m_mode == CameraMode::Fly) {
        view.view = m_flyCamera.View();
        view.projection = m_flyCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_flyCamera.Position();
    } else {
        view.view = m_orbitCamera.View();
        view.projection = m_orbitCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_orbitCamera.Position();
    }
    // A portrait lens and an off-centre projection leave room for the character list
    // without changing the player's camera or zoom when they enter the world.
    const bool preview = m_inAccountScreens && m_accountScreen->HasPreview();
    if (preview) {
        const glm::vec2 f = m_orbitCamera.FlatForward();
        const glm::vec3 focus = PlayerDrawPosition() + glm::vec3(0, 0.88f, 0);
        view.cameraPosition = focus + glm::vec3(-f.x * 3.6f, 0.38f, -f.y * 3.6f);
        view.view = glm::lookAt(view.cameraPosition, focus, glm::vec3(0, 1, 0));
        view.projection = glm::perspective(glm::radians(48.0f), window.AspectRatio(), 0.08f, 1500.0f);
        view.projection[2][0] = -0.36f;
    }
    m_lastViewProj = view.projection * view.view;
    m_lastView = view.view;
    m_lastProjection = view.projection;

    // In first person, hide the body so it doesn't block the view (it still casts a shadow).
    const bool firstPerson = !preview && m_mode == CameraMode::Player && m_orbitCamera.IsFirstPerson();
    const std::size_t firstCharacterItem = items.size();
    if (!m_inAccountScreens || m_accountScreen->HasPreview()) {
        m_playerModel.AppendDrawItems(PlayerDrawPosition(), m_playerYaw, items);
    }
    for (std::size_t i = firstCharacterItem; i < items.size(); ++i) {
        items[i].visible = !firstPerson;
    }
    m_clickMarker.AppendDrawItems(items);
    m_waypointMarker.AppendDrawItems(items, m_player.position);
    for (const Npc& npc : m_npcs) {
        if (npc.dead) {
            // Lying on their back where they stood.
            const std::size_t first = items.size();
            npc.model->AppendDrawItems(glm::vec3(0.0f), npc.restingYaw, items);
            const glm::vec3 right(std::cos(npc.restingYaw), 0.0f, -std::sin(npc.restingYaw));
            const glm::mat4 place = glm::rotate(glm::translate(glm::mat4(1.0f), npc.position + glm::vec3(0.0f, 0.14f, 0.0f)), -1.52f, right);
            for (std::size_t i = first; i < items.size(); ++i) items[i].transform = place * items[i].transform;
            continue;
        }
        if (!game::NpcPresent(m_character, npc.id)) continue;
        if (npc.scale == 1.0f) {
            npc.model->AppendDrawItems(npc.position, npc.yaw, items);
            continue;
        }
        const std::size_t first = items.size();
        npc.model->AppendDrawItems(glm::vec3(0.0f), npc.yaw, items);
        const glm::mat4 place = glm::scale(glm::translate(glm::mat4(1.0f), npc.position), glm::vec3(npc.scale));
        for (std::size_t i = first; i < items.size(); ++i) items[i].transform = place * items[i].transform;
    }
    AppendCreatureDrawItems(items);
    AppendSpellDrawItems(items);
    if (m_ringRed) AppendSelectionRing(items);
    AppendRemoteDrawItems(items);
    if (m_land != Land::Mainland) { // the island's trees, rocks and gates are far out of sight from there
        for (const GateModel& gate : m_gateModels) gate.AppendDrawItems(items);
        for (const ChoppableTree& tree : m_trees) {
            tree.AppendDrawItems(items);
        }
        for (const MineableRock& rock : m_rocks) {
            rock.AppendDrawItems(items);
        }
    }
    AppendGroundDrawItems(items);
    AppendSmokeDrawItems(items);

    // Shadows follow whatever we're looking at.
    scene.lighting.shadowCenter = m_mode == CameraMode::Fly ? m_flyCamera.Position() + m_flyCamera.Forward() * 40.0f : m_player.position;

    // Under a roof the sky's light fades, so the candles carry the room.
    const glm::vec3 eye = m_mode == CameraMode::Fly ? m_flyCamera.Position() : m_player.position;
    bool inside = false;
    for (const auto& room : scene.indoors) {
        const glm::vec2 d = glm::abs(glm::vec2(eye.x, eye.z) - room.center);
        inside = inside || (d.x < room.halfSize.x && d.y < room.halfSize.y);
    }
    m_indoors += ((inside ? 1.0f : 0.0f) - m_indoors) * 0.06f;
    SceneLighting lighting = scene.lighting;
    if (preview) {
        lighting.pointLights.insert(lighting.pointLights.begin(),
            PointLight{glm::mix(view.cameraPosition, PlayerDrawPosition(), 0.5f) + glm::vec3(0.7f, 1.9f, 0.0f),
                       {3.8f, 3.1f, 2.5f}, 4.5f});
    }
    if (m_land == Land::Mainland) { // the island keeps its own fixed sky, for the story told there
        lighting = daynight::Apply(lighting, m_options.timeOfDay ? *m_options.timeOfDay : daynight::TimeOfDay());
        // The Dreadwood keeps its own dusk whatever the hour: the sun weak and far off, a cold grey-blue fog closing
        // in, the colour drained out of everything.
        const float fromWood = glm::distance(glm::vec2(eye.x, eye.z), mainland::kDreadwood);
        const float target = m_options.shotPath.empty() ? 1.0f - glm::smoothstep(mainland::kDreadwoodRadius - 30.0f, mainland::kDreadwoodRadius + 50.0f, fromWood)
                                                        : (fromWood < mainland::kDreadwoodRadius ? 1.0f : 0.0f);
        m_gloom += (target - m_gloom) * (m_options.shotPath.empty() ? 0.02f : 1.0f);
        if (m_gloom > 0.001f) {
            const float g = m_gloom;
            lighting.sunColor = glm::mix(lighting.sunColor, glm::min(lighting.sunColor, glm::vec3(0.45f, 0.42f, 0.5f)), g);
            lighting.skyAmbient = glm::mix(lighting.skyAmbient, glm::min(lighting.skyAmbient, glm::vec3(0.12f, 0.13f, 0.18f)), g);
            lighting.groundAmbient = glm::mix(lighting.groundAmbient, glm::min(lighting.groundAmbient, glm::vec3(0.04f, 0.04f, 0.05f)), g);
            lighting.skyZenith = glm::mix(lighting.skyZenith, glm::min(lighting.skyZenith, glm::vec3(0.06f, 0.065f, 0.09f)), g);
            lighting.skyHorizon = glm::mix(lighting.skyHorizon, glm::min(lighting.skyHorizon, glm::vec3(0.15f, 0.16f, 0.2f)), g);
            lighting.fogDensity = glm::mix(lighting.fogDensity, 0.013f, g);
            lighting.grade.saturation = glm::mix(lighting.grade.saturation, 0.72f, g);
            lighting.grade.shadowTint = glm::mix(lighting.grade.shadowTint, glm::vec3(0.9f, 0.92f, 1.15f), g);
            lighting.exposure *= 1.0f + 0.25f * g;
        }
    }
    if (m_land == Land::Mainland) {
        // The weather over it all: cloud dims the sun and greys the sky, rain wets the ground, fog closes in, and a
        // storm's lightning lights everything for a moment.
        const weather::State& w = m_weather;
        const float c = w.cloud;
        const glm::vec3 grey(glm::dot(lighting.skyHorizon, glm::vec3(0.3f, 0.5f, 0.2f)));
        lighting.sunColor *= 1.0f - 0.8f * c - 0.15f * w.storm;
        const float dark = 1.0f - 0.3f * w.rain - 0.3f * w.storm; // rain clouds are heavy and dark
        lighting.skyAmbient *= (1.0f + 0.15f * c) * dark;
        lighting.skyZenith = glm::mix(lighting.skyZenith, grey * 0.8f, c) * dark;
        lighting.skyHorizon = glm::mix(lighting.skyHorizon, grey * 0.9f, c * 0.8f) * dark;
        lighting.fogDensity = glm::mix(lighting.fogDensity, std::max(lighting.fogDensity, 0.008f), w.rain * 0.6f);
        lighting.fogDensity = glm::mix(lighting.fogDensity, std::max(lighting.fogDensity, 0.015f), w.fog);
        lighting.skyHorizon = glm::mix(lighting.skyHorizon, glm::max(lighting.skyHorizon, glm::vec3(0.45f, 0.47f, 0.5f) * (0.25f + 0.75f * glm::smoothstep(-0.1f, 0.2f, lighting.sunDirection.y))), w.fog * 0.7f);
        lighting.grade.saturation *= 1.0f - 0.25f * c;
        lighting.grade.lightShafts *= 1.0f - c;
        lighting.wetness = w.rain;
        if (m_lightning > 0.0f) {
            const float f = m_lightning * m_lightning;
            lighting.skyAmbient += glm::vec3(1.4f, 1.5f, 1.8f) * f;
            lighting.skyZenith += glm::vec3(0.9f, 0.95f, 1.2f) * f;
            lighting.skyHorizon += glm::vec3(0.7f, 0.75f, 0.9f) * f;
        }
    }
    const float dim = 1.0f - 0.65f * m_indoors;
    lighting.skyAmbient *= dim;
    lighting.groundAmbient *= dim;
    view.grass = m_settings.grass;
    view.grassPush = m_player.position;
    m_renderer->Render(view, lighting, items, m_particles.Shown());
    // Waking in Miravelle: out of a white glare.
    if (m_wakeFade > 0.0f) {
        m_canvas->Begin(view.width, view.height);
        m_canvas->Rect({0.0f, 0.0f}, {static_cast<float>(view.width), static_cast<float>(view.height)}, {1.0f, 0.97f, 0.9f, std::pow(m_wakeFade, 0.6f)});
        m_canvas->End();
    }

    std::optional<glm::vec2> destination;
    if (m_destination) {
        destination = glm::vec2(m_destination->x, m_destination->z);
    }
    if (m_mode == CameraMode::Player) {
        // The map turns with the camera, unless the player wants north always up.
        m_minimap->upDirection = m_settings.rotateMinimap ? m_orbitCamera.FlatForward() : glm::vec2(0.0f, 1.0f);
    }
    if (m_inAccountScreens) {
        RenderCharacterFaces();
        m_accountScreen->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
    } else if (WorldPaused()) {
        DrawConnectionStatus(view.width, view.height);
    } else if (m_worldMap->IsOpen()) {
        m_worldMap->Draw(*m_canvas, view.width, view.height, m_playerYaw, destination, m_time);
    } else {
        m_minimap->Draw(view.width, view.height, {m_player.position.x, m_player.position.z}, m_playerYaw, destination, m_time);
        DrawWaypointHud(view.width);
        DrawRemoteLabels(view.width, view.height);
        DrawSpeechBubbles(view.width, view.height);
        DrawNpcLabels(view.width, view.height);
        DrawConnectionStatus(view.width, view.height);
        DrawQuestHud(view.width, view.height);
        DrawCreaturePlates(view.width, view.height);
        DrawFloaters(view.width, view.height);
        DrawUnitFrames(view.width, view.height);
        DrawExperienceBar(view.width, view.height);
        DrawActionBar(view.width, view.height);
        m_canvas->Begin(view.width, view.height);
        DrawClock(view.width);
        m_canvas->End();
        DrawMessages(view.width, view.height);
        if (CanOpenChat() && m_hudFont && (!m_dialogue->IsOpen() || m_chat->IsTyping())) {
            m_canvas->Begin(view.width, view.height);
            m_chat->Draw(*m_canvas, *m_hudFont, view.width, view.height, m_time);
            m_canvas->End();
        }
        m_menuBar->Find("quests")->active = m_journal->IsOpen();
        if (m_options.openLogoutMenu && m_time > 0.5f) {
            m_options.openLogoutMenu = false; // once the bar has been laid out
            if (glm::vec2 bMin, bMax; m_menuBar->ButtonRect("logout", bMin, bMax)) m_logoutMenu->Open(bMin, bMax);
        }
        if (MenuBar::Button* b = m_menuBar->Find("logout")) b->active = m_logoutMenu->IsOpen();
        m_menuBar->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
        m_logoutMenu->Draw(*m_canvas, view.width, view.height, CursorPixels());
        DrawSidePanels(view.width, view.height);
        m_lootWindow->Draw(*m_canvas, view.width, view.height, CursorPixels());
        DrawQuestLogHint(view.width, view.height);
        m_journal->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_character.quests);
        m_menuBar->Find("settings")->active = m_settingsWindow->IsOpen();
        m_settingsWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_settings);
        RenderDialoguePortrait();
        m_dialogue->Draw(*m_canvas, view.width, view.height, CursorPixels(),
            m_dialogue->IsOpen() && m_talkingTo >= 0 ? m_dialoguePortrait.Texture() : 0u);
        m_reportWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
        m_staffWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
    }
    SaveShotIfDue(view.width, view.height);
}

void MiravelleClient::SaveShotIfDue(int width, int height)
{
    RenderView view;
    view.width = width;
    view.height = height;
    // --shot: the finished frame, read straight back, then quit.
    if (!m_options.shotPath.empty() && m_time >= m_options.shotSeconds) {
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height) * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, view.width, view.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        stbi_flip_vertically_on_write(1);
        for (std::size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
        if (stbi_write_png(m_options.shotPath.c_str(), view.width, view.height, 4, pixels.data(), view.width * 4)) {
            MV_INFO("Screenshot saved to {}", m_options.shotPath);
        } else {
            MV_ERROR("Couldn't save a screenshot to {}", m_options.shotPath);
        }
        m_options.shotPath.clear();
        RequestQuit();
    }
}

MiravelleClient::Land MiravelleClient::WantedLand() const
{
    if (m_inAccountScreens) return Land::Island;
    if (game::OnMainland(m_character)) return Land::Mainland;
    return game::WorldBurned(m_character) ? Land::Burned : Land::Island;
}

void MiravelleClient::UpdateBurned()
{
    const Land land = WantedLand();
    if (land == m_land) return;
    if (!m_smokePuff) {
        MeshBuilder puff;
        puff.AddSphere(glm::mat4(1.0f), 5, 8, {0.06f, 0.05f, 0.05f, 1.0f});
        m_smokePuff.emplace(puff.Build());
    }
    const bool burned = land == Land::Burned;
    if (burned && !m_burnedScene) {
        const Uint64 start = SDL_GetTicks();
        m_burnedScene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle(true));
        // Its trees come out in the same order as the living ones: each gets its burnt shape.
        for (std::size_t i = 0; i < m_trees.size() && i < m_burnedScene->trees.size(); ++i) m_trees[i].SetBurnedShape(m_burnedScene->trees[i].mesh);
        m_burnedScene->trees.clear();
        MV_INFO("Velthymyr burned, in {} ms", SDL_GetTicks() - start);
    }
    // Sent across the sea while playing: wake slowly, in the light.
    if (land == Land::Mainland && m_land != Land::None) {
        m_wakeFade = 1.0f;
        ShowBanner("You wake in", "Miravelle", "The mainland");
    }
    m_land = land;
    m_showingBurned = burned;
    m_particles.Clear(); // nothing drifts across from the land left behind
    for (ChoppableTree& tree : m_trees) tree.ShowBurned(burned);
    // The map shows the land you're on, as it is now; and routes are planned across it.
    const bool across = land == Land::Mainland;
    const glm::vec2 mapMin = across ? mainland::kMapCenter - glm::vec2(mainland::kMapHalfSize) : glm::vec2(-tutorial::kWorldHalfSize);
    const glm::vec2 mapMax = across ? mainland::kMapCenter + glm::vec2(mainland::kMapHalfSize) : glm::vec2(tutorial::kWorldHalfSize);
    std::vector<DrawItem> mapItems{{&Shown().mesh, glm::mat4(1.0f)}};
    if (!across) {
        for (const ChoppableTree& tree : m_trees) tree.AppendDrawItems(mapItems);
        for (const MineableRock& rock : m_rocks) rock.AppendDrawItems(mapItems);
    }
    m_minimap->Capture(*m_renderer, Shown().lighting, mapItems, mapMin, mapMax);
    m_minimap->landmarks = Shown().landmarks;
    m_worldMap->SetImage(m_minimap->MapTexture(), m_minimap->MapViewProjection(), mapMin, mapMax);
    m_renderer->SetGrassMap(m_minimap->MapTexture(), m_minimap->MapViewProjection()); // grass grows where the map is green
    m_worldMap->SetTerrain(&tutorial::TerrainHeight, tutorial::kSeaLevel); // its coast and hills, over the new area
    m_worldMap->SetLandmarks(Shown().landmarks);
    m_worldMap->SetTitle(Shown().mapTitle);
    m_route.clear();
    m_planning = false;
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor, mapMin, mapMax);
    if (m_destination) PlanRoute(); // somewhere to go already (set before the land was ready)
}

void MiravelleClient::DrawBurnLoading(int width, int height)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(0.02f, 0.01f, 0.01f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const glm::vec2 size(static_cast<float>(width), static_cast<float>(height));
    m_canvas->Begin(width, height);
    // Embers glowing up from the bottom of the dark.
    m_canvas->Rect({0.0f, 0.0f}, size, {0.025f, 0.012f, 0.01f, 1.0f});
    for (int i = 0; i < 14; ++i) {
        const float k = static_cast<float>(i) / 14.0f;
        m_canvas->Rect({0.0f, size.y * (0.55f + 0.45f * k)}, size, {0.32f, 0.07f, 0.02f, 0.06f});
    }
    if (m_bannerTitleFont && m_hudFont) {
        const std::string title = "Velthymyr Burns";
        const std::string line = "Smoke hangs over the island. The woods are still burning.";
        const float tw = m_bannerTitleFont->Measure(title), lw = m_hudFont->Measure(line);
        const float y = size.y * 0.42f;
        m_canvas->TextHalo(*m_bannerTitleFont, {(size.x - tw) * 0.5f, y}, title, {0.93f, 0.55f, 0.3f, 1.0f}, {0.0f, 0.0f, 0.0f, 0.6f}, 2.0f);
        m_canvas->Text(*m_hudFont, {(size.x - lw) * 0.5f, y + m_bannerTitleFont->LineHeight() + 12.0f}, line, {0.75f, 0.6f, 0.52f, 1.0f});
        const std::string wait = "Loading\xE2\x80\xA6";
        const float ww = m_hudFont->Measure(wait);
        m_canvas->Text(*m_hudFont, {(size.x - ww) * 0.5f, size.y * 0.8f}, wait, {0.6f, 0.45f, 0.38f, 1.0f});
    }
    m_canvas->End();
}

void MiravelleClient::AppendSmokeDrawItems(std::vector<DrawItem>& items) const
{
    if (!m_smokePuff) return;
    // Columns of smoke: puffs rising, swelling and thinning, leaning away on the wind.
    constexpr int kPuffs = 9;
    for (std::size_t s = 0; s < Shown().smoke.size(); ++s) {
        const glm::vec3 base = Shown().smoke[s];
        for (int k = 0; k < kPuffs; ++k) {
            const float t = std::fmod(m_time * 0.045f + static_cast<float>(k) / kPuffs + static_cast<float>(s) * 0.37f, 1.0f);
            const glm::vec3 at = base + glm::vec3(t * t * 14.0f, 1.5f + t * 34.0f, t * t * 5.0f) +
                                 glm::vec3(std::sin(static_cast<float>(k) * 2.1f + m_time * 0.3f), 0.0f, std::cos(static_cast<float>(k) * 1.7f)) * 1.2f;
            DrawItem puff{&*m_smokePuff, glm::scale(glm::translate(glm::mat4(1.0f), at), glm::vec3(2.5f + t * 9.0f))};
            puff.castsShadow = false;
            puff.alpha = 0.42f * (1.0f - t) * std::min(1.0f, t * 8.0f);
            items.push_back(puff);
        }
    }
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
