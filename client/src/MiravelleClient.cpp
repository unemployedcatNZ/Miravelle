#include "MiravelleClient.h"

#include "miravelle/shared/world/TutorialTerrain.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/Version.h"

#include <glm/gtc/constants.hpp>
#include <SDL3/SDL.h>

#include <cmath>
#include <format>
#include <string>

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
    m_renderer = std::make_unique<Renderer>();

    const Uint64 start = SDL_GetTicks();
    m_scene = std::make_unique<TutorialCastleScene>(BuildTutorialCastle());

    SpawnTrees();
    // The minimap photographs the area once from above, trees and all.
    m_minimap = std::make_unique<Minimap>();
    std::vector<DrawItem> mapItems{{&m_scene->mesh, glm::mat4(1.0f)}};
    for (const ChoppableTree& tree : m_trees) {
        tree.AppendDrawItems(mapItems);
    }
    m_minimap->Capture(*m_renderer, m_scene->lighting, mapItems, glm::vec2(-tutorial::kWorldHalfSize), glm::vec2(tutorial::kWorldHalfSize));
    SpawnNpcs();
    m_pathfinder = std::make_unique<Pathfinder>(*m_scene->collision, m_motor);
    m_minimap->landmarks = m_scene->landmarks;

    // The full map (M) reuses the minimap's image of the area.
    m_canvas = std::make_unique<Canvas>();
    m_worldMap = std::make_unique<WorldMap>(AssetsDirectory());
    m_worldMap->SetImage(m_minimap->MapTexture(), m_minimap->MapViewProjection(), glm::vec2(-tutorial::kWorldHalfSize),
        glm::vec2(tutorial::kWorldHalfSize));
    m_worldMap->SetTerrain(&tutorial::TerrainHeight, tutorial::kSeaLevel);
    m_worldMap->SetLandmarks(m_scene->landmarks);
    m_worldMap->SetTitle(m_scene->mapTitle);
    m_hudFont = Font::Load(AssetsDirectory() + "fonts/EBGaramond.ttf", 17.0f);
    m_dialogue = std::make_unique<DialogueBox>(AssetsDirectory());
    m_bannerFont = Font::Load(AssetsDirectory() + "fonts/Cinzel.ttf", 18.0f);
    m_bannerTitleFont = Font::Load(AssetsDirectory() + "fonts/Cinzel.ttf", 34.0f);
    m_journal = std::make_unique<QuestJournal>(AssetsDirectory());
    m_keyFont = Font::Load(AssetsDirectory() + "fonts/Cinzel.ttf", 15.0f);
    m_hintTitleFont = Font::Load(AssetsDirectory() + "fonts/Cinzel.ttf", 28.0f);
    m_hintFont = Font::Load(AssetsDirectory() + "fonts/EBGaramond.ttf", 23.0f);
    m_menuBar = std::make_unique<MenuBar>(AssetsDirectory());
    m_menuBar->Add({"skills", "Skills", "K", MenuBar::Icon::Skills});
    m_menuBar->Add({"quests", "Quest Log", "Q", MenuBar::Icon::QuestLog});
    m_menuBar->Add({"bag", "Bag", "B", MenuBar::Icon::Bag});
    m_menuBar->Add({"settings", "Settings", "Esc", MenuBar::Icon::Settings});
    m_bagWindow = std::make_unique<BagWindow>(AssetsDirectory());
    m_skillsWindow = std::make_unique<SkillsWindow>(AssetsDirectory());
    m_settingsWindow = std::make_unique<SettingsWindow>(AssetsDirectory());
    m_settingsPath = GameSettings::DefaultPath();
    m_settings.Load(m_settingsPath);
    ApplySettings();
    {
        Quest duty;
        duty.id = "report_for_duty";
        duty.title = "Report for Duty";
        duty.giver = "Kyron";
        duty.location = "The Castle";
        duty.description = "Kyron, who commands what remains of the garrison, met me at the castle gate. The defenders are short of every hand "
                           "they had, and he has asked me to report to Lieutenant Kylia in the courtyard beyond the gate.";
        duty.completedText = "I reported to Lieutenant Kylia in the courtyard. My first orders: help Carla, a maid who stayed behind in the village to the east.";
        duty.objectives = {{"Report to Lieutenant Kylia in the castle courtyard."}};
        duty.xpReward = 100;
        m_quests.Add(std::move(duty));
    }
    {
        Quest logs;
        logs.id = "logs_for_carla";
        logs.title = "Logs for Carla";
        logs.giver = "Carla the Maid";
        logs.location = "Abandoned Village";
        logs.description = "Carla, a maid who stayed behind when the village emptied, keeps the fires going for the garrison. "
                           "She gave me a stone axe and asked me to cut down a tree and bring her the logs.";
        logs.completedText = "I felled my first tree and brought the logs to Carla. She told me to keep the axe; I'll need it.";
        logs.objectives = {{"Cut down a tree with your Stone Axe."}, {"Bring the logs to Carla the Maid."}};
        logs.xpReward = 150;
        m_quests.Add(std::move(logs));
    }
    MV_INFO("Scene ready in {} ms", SDL_GetTicks() - start);
    if (!m_options.exportCollision.empty()) {
        ExportCollision(m_options.exportCollision);
        RequestQuit();
        return;
    }

    Respawn();
    if (m_options.spawn) {
        const glm::vec2 s = *m_options.spawn;
        m_player.position = glm::vec3(s.x, m_scene->collision->GroundHeight(s.x, s.y, 1000.0f, 0.0f), s.y);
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
    for (const auto& [id, stage] : m_options.questStage) {
        m_quests.SetStage(id, stage == "complete" ? QuestStage::Complete : QuestStage::Active);
        if (id == "logs_for_carla") { // as if Carla had given us the axe
            m_quests.SetStage("report_for_duty", QuestStage::Complete);
            m_skills.Find("lumbering")->unlocked = true;
            m_bag.Add("stone_axe");
        }
    }
    for (const auto& [item, count] : m_options.items) {
        m_bag.Add(item, count);
        if (item == "stone_axe") {
            m_skills.Find("lumbering")->unlocked = true;
        }
    }
    if (m_options.chop && !m_trees.empty()) {
        int nearest = 0;
        for (int i = 1; i < static_cast<int>(m_trees.size()); ++i) {
            if (glm::distance(m_trees[static_cast<std::size_t>(i)].Base(), m_player.position) <
                glm::distance(m_trees[static_cast<std::size_t>(nearest)].Base(), m_player.position)) {
                nearest = i;
            }
        }
        GoChop(nearest);
    }
    if (m_options.openBag) {
        ToggleBag();
    }
    if (m_options.openSkills) {
        ToggleSkills();
    }
    if (m_options.startXp > 0) {
        m_experience = Experience(m_options.startXp);
    }
    m_xpBarShown = static_cast<float>(m_experience.Level()) + m_experience.Progress();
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
    if (m_options.talk && !m_npcs.empty()) {
        TalkTo(0);
    }
    if (m_options.cameraPosition) {
        m_mode = CameraMode::Fly;
        m_flyCamera = FlyCamera(*m_options.cameraPosition, 90.0f, 0.0f);
        m_flyCamera.LookAt(m_options.cameraLookAt.value_or(*m_options.cameraPosition + glm::vec3(0, 0, 1)));
    }

    StartNetwork();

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
    m_playerYaw = glm::radians(90.0f - m_scene->spawnYawDegrees); // character yaw: 0 faces +Z
    m_orbitCamera.SetYawDegrees(m_scene->spawnYawDegrees);
    m_destination.reset();
    m_route.clear();
}

glm::vec2 MiravelleClient::CursorPixels() const
{
    float x = 0.0f, y = 0.0f;
    SDL_GetMouseState(&x, &y);
    return glm::vec2(x, y) * GetWindow().PixelScale();
}

void MiravelleClient::PixelRay(glm::vec2 pixel, glm::vec3& origin, glm::vec3& direction) const
{
    const Window& window = GetWindow();
    const float w = static_cast<float>(window.PixelWidth());
    const float h = static_cast<float>(window.PixelHeight());
    const glm::vec2 ndc(2.0f * pixel.x / w - 1.0f, 1.0f - 2.0f * pixel.y / h);

    const glm::mat4 inv = glm::inverse(m_lastViewProj);
    glm::vec4 nearPoint = inv * glm::vec4(ndc, -1.0f, 1.0f);
    glm::vec4 farPoint = inv * glm::vec4(ndc, 1.0f, 1.0f);
    nearPoint /= nearPoint.w;
    farPoint /= farPoint.w;
    origin = glm::vec3(nearPoint);
    direction = glm::normalize(glm::vec3(farPoint - nearPoint));
}

std::optional<glm::vec3> MiravelleClient::PickWorld(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    if (m_scene->collision->Raycast(origin, direction, 400.0f, hit)) {
        return hit;
    }
    return std::nullopt;
}

int MiravelleClient::PickNpc(glm::vec2 pixel) const
{
    glm::vec3 origin, direction, hit;
    PixelRay(pixel, origin, direction);
    // Something solid in front of them (a wall) blocks the click.
    const float blocked = m_scene->collision->Raycast(origin, direction, 400.0f, hit) ? glm::distance(origin, hit) + 0.5f : 1e9f;
    int best = -1;
    float bestDistance = blocked;
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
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
    // Kyron stands on the road just outside the castle gate, facing the way travellers arrive.
    Npc kyron;
    kyron.name = "Kyron";
    const float z = -47.0f;
    const float x = tutorial::RoadCenterX(z) + 3.0f;
    kyron.position = glm::vec3(x, m_scene->collision->GroundHeight(x, z, 1000.0f, 0.0f), z);
    kyron.yaw = kyron.restingYaw = glm::pi<float>(); // facing south, down the road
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
    kylia.name = "Lieutenant Kylia";
    kylia.position = glm::vec3(3.0f, m_scene->collision->GroundHeight(3.0f, -12.0f, 1000.0f, 0.0f), -12.0f);
    kylia.yaw = kylia.restingYaw = glm::pi<float>(); // facing south, toward the gate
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
    carla.name = "Carla the Maid";
    const glm::vec2 cp = tutorial::kVillageCenter + glm::vec2(10.0f, -1.0f);
    carla.position = glm::vec3(cp.x, m_scene->collision->GroundHeight(cp.x, cp.y, 1000.0f, 0.0f), cp.y);
    carla.yaw = carla.restingYaw = glm::half_pi<float>(); // facing west, toward the castle road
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

    // NPCs are solid: you walk around them, not through them.
    for (const Npc& npc : m_npcs) {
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
    const glm::vec2 spot = at + glm::normalize(here - at) * 1.3f;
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
    m_dialogue->Open(n.name, DialogueFor(n));
    MV_INFO("Talking to {}", n.name);
}

void MiravelleClient::UpdateNpcs(float deltaSeconds)
{
    const glm::vec2 here(m_player.position.x, m_player.position.z);

    // Arrived next to the NPC we were walking to.
    if (m_talkTarget >= 0) {
        const Npc& n = m_npcs[static_cast<std::size_t>(m_talkTarget)];
        if (glm::distance(here, glm::vec2(n.position.x, n.position.z)) <= Npc::kTalkDistance) {
            StartConversation(m_talkTarget);
        } else if (!m_destination) {
            m_talkTarget = -1; // couldn't get there
        }
    }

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
        // Face whoever they're talking to, otherwise go back to their usual stance.
        float target = n.restingYaw;
        if (i == m_talkingTo) {
            const glm::vec2 toPlayer = here - glm::vec2(n.position.x, n.position.z);
            target = std::atan2(toPlayer.x, toPlayer.y);
        }
        n.yaw += AngleDelta(n.yaw, target) * std::min(1.0f, deltaSeconds * 6.0f);
        n.model->Animate(0.0f, true, deltaSeconds);
    }
    m_dialogue->Update(deltaSeconds);
    constexpr float kBannerSeconds = 4.0f;
    if (!m_banners.empty() && (m_bannerTime += deltaSeconds) > kBannerSeconds) {
        m_banners.pop_front();
        m_bannerTime = 0.0f;
    }
    // The XP bar fills smoothly rather than jumping.
    const float xpTarget = static_cast<float>(m_experience.Level()) + m_experience.Progress();
    m_xpBarShown += (xpTarget - m_xpBarShown) * std::min(1.0f, deltaSeconds * 4.0f);
    if (std::abs(xpTarget - m_xpBarShown) < 0.0005f) {
        m_xpBarShown = xpTarget;
    }
    if (m_questLogHintTime >= 0.0f) {
        m_questLogHintTime += deltaSeconds;
    }
}

std::vector<std::string> MiravelleClient::DialogueFor(const Npc& npc) const
{
    // Placeholder words for the opening quest; the real script comes later.
    const QuestStage duty = m_quests.Stage("report_for_duty");
    if (npc.name == "Kyron") {
        switch (duty) {
        case QuestStage::NotStarted:
            return {
                "Easy there, traveller. You have the look of someone who has walked a long, hard road to reach these gates.",
                "I am Kyron. What remains of the garrison answers to me now. Velthymyr has known kinder days than these.",
                "We are short of every hand we had. If you can hold a blade, you can earn your bread here.",
                "Go through the gate and report to Lieutenant Kylia in the courtyard. Tell the lieutenant I sent you.",
            };
        case QuestStage::Active:
            return {"Lieutenant Kylia is in the courtyard, just past the gate. Go on, report for duty."};
        case QuestStage::Complete:
            return {"So the lieutenant has put you to work. Good. Do as Kylia says and you may yet live to see the mainland."};
        }
    }
    if (npc.name == "Lieutenant Kylia") {
        switch (duty) {
        case QuestStage::NotStarted:
            return {"I have no time for strangers. If you mean to be of use, speak with Kyron at the gate first."};
        case QuestStage::Active:
            return {
                "Kyron sent you? Then stand straight when you speak to me.",
                "Lieutenant Kylia, of what is left of the castle guard. We held these walls for nine days. Most of my soldiers are still out there.",
                "You are under my command now, recruit, and here are your first orders.",
                "Carla, a maid, stayed behind when the village to the east emptied. She keeps our fires going, and she needs a strong back. Go and help her.",
            };
        case QuestStage::Complete:
            if (m_quests.Stage("logs_for_carla") == QuestStage::Complete) {
                return {"Carla says you swing an axe well enough. Good. Rest while you can, recruit."};
            }
            return {"Carla is waiting for you in the village to the east, recruit. Off you go."};
        }
    }
    if (npc.name == "Carla the Maid") {
        if (duty != QuestStage::Complete) {
            return {"Oh! A new face. You'll want to see the soldiers up at the castle first, dear. They'll not thank me for keeping you."};
        }
        switch (m_quests.Stage("logs_for_carla")) {
        case QuestStage::NotStarted:
            return {
                "The lieutenant sent you? Bless her. I'm Carla. I kept house for the families here, before the siege came and they all fled.",
                "Somebody has to keep the fires going for the soldiers, and every woodpile in the village is burned or buried.",
                "Here, take this. It's only a stone axe, but it'll bite. There are good trees just past the houses, on the castle side of the village.",
                "Cut one down and bring me the logs. And mind your fingers, dear.",
            };
        case QuestStage::Active:
            if (m_bag.Has("logs")) {
                return {
                    "Oh, lovely! Those will keep the fires burning a good while.",
                    "You've a knack for it. Keep that axe, you'll want it again before long.",
                };
            }
            return {"The trees are just past the houses, on the castle side of the village. Click on one to start chopping, then bring me the logs."};
        case QuestStage::Complete:
            return {"Thank you again, dear. Those logs are already crackling away."};
        }
    }
    return {"..."};
}

void MiravelleClient::FinishConversation(const Npc& npc)
{
    const QuestStage duty = m_quests.Stage("report_for_duty");
    if (npc.name == "Kyron" && duty == QuestStage::NotStarted) {
        m_quests.SetStage("report_for_duty", QuestStage::Active);
        const Quest* quest = m_quests.Find("report_for_duty");
        ShowBanner("Quest started", quest->title, quest->xpReward > 0 ? std::format("Reward: {} XP", quest->xpReward) : std::string());
        if (!m_questLogHintShown) {
            m_questLogHintShown = true;
            m_questLogHintTime = 0.0f;
            m_menuBar->Find("quests")->highlighted = true; // glows until the Quest Log is opened
        }
    } else if (npc.name == "Lieutenant Kylia" && duty == QuestStage::Active) {
        m_quests.SetStage("report_for_duty", QuestStage::Complete);
        const Quest* quest = m_quests.Find("report_for_duty");
        ShowBanner("Quest complete", quest->title, quest->xpReward > 0 ? std::format("+{} XP", quest->xpReward) : std::string());
        GainExperience(quest->xpReward, quest->title);
    } else if (npc.name == "Carla the Maid" && duty == QuestStage::Complete) {
        const Quest* quest = m_quests.Find("logs_for_carla");
        const QuestStage logs = quest->stage;
        if (logs == QuestStage::NotStarted) {
            m_quests.SetStage("logs_for_carla", QuestStage::Active);
            ShowBanner("Quest started", quest->title, std::format("Reward: {} XP", quest->xpReward));
            GiveItem("stone_axe", 1, "Carla hands you a Stone Axe.");
            m_menuBar->Find("bag")->highlighted = true;
            UnlockSkill("lumbering");
        } else if (logs == QuestStage::Active && m_bag.Has("logs")) {
            const int given = m_bag.Remove("logs", m_bag.Count("logs"));
            ShowMessage(given == 1 ? "You give Carla the logs." : std::format("You give Carla {} logs.", given));
            m_quests.SetStage("logs_for_carla", QuestStage::Complete);
            ShowBanner("Quest complete", quest->title, std::format("+{} XP", quest->xpReward));
            GainExperience(quest->xpReward, quest->title);
        }
    }
}

const char* MiravelleClient::QuestMarkerFor(const Npc& npc) const
{
    const QuestStage duty = m_quests.Stage("report_for_duty");
    if (npc.name == "Kyron" && duty == QuestStage::NotStarted) {
        return "!";
    }
    if (npc.name == "Lieutenant Kylia" && duty == QuestStage::Active) {
        return "?";
    }
    if (npc.name == "Carla the Maid" && duty == QuestStage::Complete) {
        const QuestStage logs = m_quests.Stage("logs_for_carla");
        if (logs == QuestStage::NotStarted) {
            return "!";
        }
        if (logs == QuestStage::Active && m_bag.Has("logs")) {
            return "?";
        }
    }
    return "";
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
    m_journal->Open(m_quests);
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
    m_orbitCamera.fovDegrees = m_settings.fieldOfView;
    m_orbitCamera.mouseSensitivity = 0.15f * m_settings.mouseSensitivity;
    if (!m_settings.rotateMinimap) {
        m_minimap->upDirection = {0.0f, 1.0f}; // north up
    }
}

void MiravelleClient::DrawQuestLogHint(int screenWidth, int screenHeight)
{
    // A big card in the middle of the screen for new players: "Press [Q] or click the journal...",
    // with a trail of gold dots leading down to the Quest Log button. It stays until the Quest Log is
    // opened (or for half a minute), and the button keeps glowing after that.
    constexpr float kDelay = 1.2f; // let the "Quest started" banner have its moment first
    constexpr float kHintSeconds = 30.0f;
    const float t = m_questLogHintTime - kDelay;
    if (m_questLogHintTime < 0.0f || t < 0.0f || t > kHintSeconds || !m_hintTitleFont || !m_hintFont || !m_keyFont) {
        return;
    }
    const float a = std::min(1.0f, t / 0.4f) * std::min(1.0f, (kHintSeconds - t) / 0.8f);
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const glm::vec4 ink{0.24f, 0.15f, 0.08f, a};
    const glm::vec4 redInk{0.55f, 0.13f, 0.08f, a};

    const std::string heading = "Your Quest Log";
    const std::string before = "Press", middle = "or click the journal in the corner";
    const std::string footer = "Your quests, and what to do next, are kept there.";
    const float keySize = m_hintFont->LineHeight() + 10.0f;
    const float lineWidth = m_hintFont->Measure(before) + 12.0f + keySize + 12.0f + m_hintFont->Measure(middle);
    const float width = std::max({lineWidth, m_hintTitleFont->Measure(heading), m_hudFont->Measure(footer)}) + 70.0f;
    const float height = m_hintTitleFont->LineHeight() + keySize + m_hudFont->LineHeight() + 72.0f;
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
            // Curve down and across, like a thread.
            const glm::vec2 mid(to.x, from.y);
            const glm::vec2 p = (1.0f - f) * (1.0f - f) * from + 2.0f * (1.0f - f) * f * mid + f * f * to;
            const float r = 3.0f + 2.0f * f;
            m_canvas->Rect(p - r, p + r, {1.0f, 0.8f, 0.3f, a * (0.35f + 0.55f * f)}, r);
        }
    }

    // The card: a dark leather frame and a parchment face, with a soft golden glow behind it.
    const float glow = 0.5f + 0.5f * std::sin(t * 4.0f);
    m_canvas->Rect(min - 10.0f, max + 10.0f, {1.0f, 0.75f, 0.25f, (0.08f + 0.08f * glow) * a}, 22.0f);
    m_canvas->Rect(min + 5.0f, max + 5.0f, {0.0f, 0.0f, 0.0f, 0.35f * a}, 14.0f);
    m_canvas->Rect(min, max, {0.17f, 0.1f, 0.055f, 0.96f * a}, 14.0f, 2.0f, {0.85f, 0.65f, 0.25f, (0.6f + 0.4f * glow) * a});
    const glm::vec2 pageMin = min + 8.0f, pageMax = max - 8.0f;
    m_canvas->Rect(pageMin, pageMax, {0.93f, 0.86f, 0.7f, 0.98f * a}, 9.0f, 1.0f, {0.24f, 0.15f, 0.08f, 0.5f * a});

    float y = pageMin.y + 18.0f;
    const float hw = m_hintTitleFont->Measure(heading);
    m_canvas->Text(*m_hintTitleFont, {w * 0.5f - hw * 0.5f, y}, heading, redInk);
    y += m_hintTitleFont->LineHeight() + 12.0f;

    float x = w * 0.5f - lineWidth * 0.5f;
    const float textY = y + (keySize - m_hintFont->LineHeight()) * 0.5f;
    x += m_canvas->Text(*m_hintFont, {x, textY}, before, ink) + 12.0f;
    // The Q key as a raised keycap, pulsing.
    const float press = glow * 2.0f;
    m_canvas->Rect({x, y + 3.0f}, {x + keySize, y + keySize + 3.0f}, {0.24f, 0.15f, 0.08f, a}, 7.0f);
    m_canvas->Rect({x, y + press * 0.5f}, {x + keySize, y + keySize + press * 0.5f}, {0.98f, 0.94f, 0.84f, a}, 7.0f, 2.0f, {0.24f, 0.15f, 0.08f, a});
    const float kw = m_hintTitleFont->Measure("Q");
    m_canvas->Text(*m_hintTitleFont, {x + (keySize - kw) * 0.5f, y + press * 0.5f + (keySize - m_hintTitleFont->LineHeight()) * 0.5f}, "Q", redInk);
    x += keySize + 12.0f;
    m_canvas->Text(*m_hintFont, {x, textY}, middle, ink);
    y += keySize + 14.0f;

    const float fw = m_hudFont->Measure(footer);
    m_canvas->Text(*m_hudFont, {w * 0.5f - fw * 0.5f, y}, footer, {0.24f, 0.15f, 0.08f, 0.7f * a});
    m_canvas->End();
}

void MiravelleClient::ShowBanner(std::string heading, std::string title, std::string detail)
{
    if (m_banners.empty()) {
        m_bannerTime = 0.0f;
    }
    m_banners.push_back({std::move(heading), std::move(title), std::move(detail)});
}

void MiravelleClient::GainExperience(std::int64_t amount, const std::string& reason)
{
    if (amount <= 0) {
        return;
    }
    const int gained = m_experience.Add(amount);
    MV_INFO("+{} XP ({}): {} total, level {}", amount, reason, m_experience.Total(), m_experience.Level());
    if (gained > 0) {
        ShowBanner("Level up", std::format("Level {}", m_experience.Level()),
            m_experience.IsMaxLevel() ? "The highest level there is" : "You feel stronger");
    }
}

void MiravelleClient::DrawExperienceBar(int screenWidth, int screenHeight)
{
    if (!m_hudFont || !m_bannerFont) {
        return;
    }
    // A slim bar along the bottom of the screen, left of the menu bar, with the level in a badge.
    const float w = static_cast<float>(screenWidth), h = static_cast<float>(screenHeight);
    const float right = (m_menuBar->BarMin().x > 0.0f ? m_menuBar->BarMin().x : w - 260.0f) - 18.0f;
    const float badge = 36.0f;
    const glm::vec2 badgeCenter(18.0f + badge * 0.5f, h - 18.0f - badge * 0.5f);
    const float barLeft = badgeCenter.x + badge * 0.5f - 4.0f;
    const glm::vec2 barMin(barLeft, badgeCenter.y - 6.0f), barMax(right, badgeCenter.y + 6.0f);

    const int shownLevel = static_cast<int>(m_xpBarShown);
    const float fill = m_experience.IsMaxLevel() && shownLevel >= experience::kMaxLevel ? 1.0f : m_xpBarShown - static_cast<float>(shownLevel);

    m_canvas->Begin(screenWidth, screenHeight);
    m_canvas->Rect(barMin + 2.0f, barMax + 2.0f, {0.0f, 0.0f, 0.0f, 0.35f}, 6.0f);
    m_canvas->Rect(barMin, barMax, {0.06f, 0.05f, 0.04f, 0.85f}, 6.0f, 1.0f, {0.62f, 0.47f, 0.24f, 1.0f});
    if (fill > 0.0f) {
        const glm::vec2 inMin = barMin + 2.0f, inMax = barMax - 2.0f;
        const float x = inMin.x + (inMax.x - inMin.x) * std::clamp(fill, 0.0f, 1.0f);
        m_canvas->Rect(inMin, {std::max(x, inMin.x + 8.0f), inMax.y}, {0.86f, 0.66f, 0.2f, 1.0f}, 4.0f);
        m_canvas->Rect(inMin, {std::max(x, inMin.x + 8.0f), inMin.y + (inMax.y - inMin.y) * 0.45f}, {1.0f, 0.9f, 0.55f, 0.35f}, 4.0f);
    }
    // Faint marks every tenth of the level.
    for (int i = 1; i < 10; ++i) {
        const float x = barMin.x + (barMax.x - barMin.x) * static_cast<float>(i) / 10.0f;
        m_canvas->Rect({x - 0.5f, barMin.y + 3.0f}, {x + 0.5f, barMax.y - 3.0f}, {0.0f, 0.0f, 0.0f, 0.35f});
    }

    // The level badge.
    m_canvas->Rect(badgeCenter - badge * 0.5f - 2.0f, badgeCenter + badge * 0.5f + 2.0f, {0.0f, 0.0f, 0.0f, 0.35f}, badge * 0.5f + 2.0f);
    m_canvas->Rect(badgeCenter - badge * 0.5f, badgeCenter + badge * 0.5f, {0.17f, 0.1f, 0.055f, 1.0f}, badge * 0.5f, 2.0f,
        {0.85f, 0.65f, 0.25f, 1.0f});
    const std::string level = std::to_string(m_experience.Level());
    const float lw = m_bannerFont->Measure(level);
    m_canvas->Text(*m_bannerFont, {badgeCenter.x - lw * 0.5f, badgeCenter.y - m_bannerFont->LineHeight() * 0.5f}, level, {1.0f, 0.84f, 0.4f, 1.0f});

    // Hovering the bar shows the numbers.
    const glm::vec2 mouse = CursorPixels();
    if (mouse.x >= badgeCenter.x - badge * 0.5f && mouse.x <= barMax.x && mouse.y >= badgeCenter.y - badge * 0.5f && mouse.y <= h) {
        const std::string text = m_experience.IsMaxLevel()
            ? std::format("Level {}  \xC2\xB7  {} XP", m_experience.Level(), m_experience.Total())
            : std::format("Level {}  \xC2\xB7  {} / {} XP  \xC2\xB7  {} to level {}", m_experience.Level(), m_experience.IntoLevel(),
                  m_experience.LevelSize(), m_experience.LevelSize() - m_experience.IntoLevel(), m_experience.Level() + 1);
        const float tw = m_hudFont->Measure(text);
        const glm::vec2 at(std::clamp(mouse.x - tw * 0.5f, 12.0f, w - tw - 12.0f), barMin.y - 18.0f - m_hudFont->LineHeight());
        m_canvas->Rect(at - glm::vec2(10.0f, 5.0f), at + glm::vec2(tw + 10.0f, m_hudFont->LineHeight() + 5.0f), {0.06f, 0.05f, 0.04f, 0.9f}, 7.0f, 1.0f,
            {0.62f, 0.47f, 0.24f, 1.0f});
        m_canvas->Text(*m_hudFont, at, text, {1.0f, 0.88f, 0.6f, 1.0f});
    }
    m_canvas->End();
}

void MiravelleClient::DrawQuestHud(int screenWidth, int screenHeight)
{
    if (!m_hudFont || !m_bannerFont || !m_bannerTitleFont) {
        return;
    }
    m_canvas->Begin(screenWidth, screenHeight);

    // Tracker in the top left: each active quest and what to do next.
    glm::vec2 at(24.0f, 22.0f);
    for (const Quest& q : m_quests.All()) {
        if (q.stage != QuestStage::Active || !m_settings.showQuestTracker) {
            continue;
        }
        const std::string objective = q.CurrentObjective();
        const float w = std::max(m_bannerFont->Measure(q.title), m_hudFont->Measure(objective));
        const float h = m_bannerFont->LineHeight() + m_hudFont->LineHeight() + 6.0f;
        m_canvas->Rect(at - glm::vec2(12.0f, 8.0f), at + glm::vec2(w + 12.0f, h + 8.0f), {0.06f, 0.05f, 0.04f, 0.72f}, 9.0f, 1.0f,
            {0.5f, 0.4f, 0.25f, 0.9f});
        m_canvas->Text(*m_bannerFont, at, q.title, {1.0f, 0.84f, 0.4f, 1.0f});
        m_canvas->Text(*m_hudFont, at + glm::vec2(0.0f, m_bannerFont->LineHeight() + 6.0f), objective, {0.92f, 0.88f, 0.78f, 1.0f});
        at.y += h + 26.0f;
    }

    // "Quest started" / "Quest complete" / "Level up" across the upper middle of the screen, fading out.
    constexpr float kBannerSeconds = 4.0f;
    if (!m_banners.empty()) {
        const Banner& banner = m_banners.front();
        const float fadeIn = std::min(1.0f, m_bannerTime / 0.3f);
        const float fadeOut = std::min(1.0f, (kBannerSeconds - m_bannerTime) / 0.8f);
        const float a = fadeIn * fadeOut;
        const float cx = static_cast<float>(screenWidth) * 0.5f;
        const float y = static_cast<float>(screenHeight) * 0.22f;
        const float hw = m_bannerFont->Measure(banner.heading);
        const float tw = m_bannerTitleFont->Measure(banner.title);
        m_canvas->TextHalo(*m_bannerFont, {cx - hw * 0.5f, y}, banner.heading, {0.92f, 0.88f, 0.78f, a}, {0.0f, 0.0f, 0.0f, a}, 1.4f);
        const float titleY = y + m_bannerFont->LineHeight() + 4.0f;
        m_canvas->TextHalo(*m_bannerTitleFont, {cx - tw * 0.5f, titleY}, banner.title, {1.0f, 0.82f, 0.32f, a}, {0.0f, 0.0f, 0.0f, a}, 2.0f);
        if (!banner.detail.empty()) {
            const float dw = m_bannerFont->Measure(banner.detail);
            m_canvas->TextHalo(*m_bannerFont, {cx - dw * 0.5f, titleY + m_bannerTitleFont->LineHeight() + 4.0f}, banner.detail,
                {0.92f, 0.88f, 0.78f, a}, {0.0f, 0.0f, 0.0f, a}, 1.4f);
        }
    }
    m_canvas->End();
}

void MiravelleClient::DrawNpcLabels(int screenWidth, int screenHeight)
{
    if (!m_hudFont) {
        return;
    }
    const int hovered = (GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) || m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) ||
                          m_bagWindow->Contains(CursorPixels()) || m_skillsWindow->Contains(CursorPixels()))
        ? -1
        : PickNpc(CursorPixels());
    const bool overUi = GetWindow().IsMouseCaptured() || m_dialogue->Contains(CursorPixels()) || m_menuBar->Contains(CursorPixels()) ||
                        m_journal->Contains(CursorPixels()) || m_settingsWindow->Contains(CursorPixels()) || m_bagWindow->Contains(CursorPixels()) ||
                        m_skillsWindow->Contains(CursorPixels());
    const int hoveredTree = hovered < 0 && !overUi ? PickTree(CursorPixels()) : -1;
    m_canvas->Begin(screenWidth, screenHeight);
    for (int i = 0; i < static_cast<int>(m_npcs.size()); ++i) {
        const Npc& n = m_npcs[static_cast<std::size_t>(i)];
        if (glm::distance(n.position, m_player.position) > 35.0f) {
            continue;
        }
        // Name above their head, in yellow.
        const glm::vec4 clip = m_lastViewProj * glm::vec4(n.position + glm::vec3(0.0f, Npc::kHeight + 0.35f, 0.0f), 1.0f);
        if (clip.w <= 0.1f) {
            continue;
        }
        const glm::vec2 ndc = glm::vec2(clip) / clip.w;
        const glm::vec2 p((ndc.x * 0.5f + 0.5f) * static_cast<float>(screenWidth), (0.5f - ndc.y * 0.5f) * static_cast<float>(screenHeight));
        const float w = m_hudFont->Measure(n.name);
        const glm::vec4 color = i == hovered ? glm::vec4(1.0f, 0.95f, 0.6f, 1.0f) : glm::vec4(1.0f, 0.84f, 0.3f, 1.0f);
        if (m_settings.showNames) {
            m_canvas->TextHalo(*m_hudFont, {p.x - w * 0.5f, p.y - m_hudFont->LineHeight()}, n.name, color, {0.0f, 0.0f, 0.0f, 1.0f}, 1.4f);
        }
        // Quest marker above the name, bobbing gently.
        if (const std::string marker = QuestMarkerFor(n); !marker.empty() && m_bannerTitleFont) {
            const float mw = m_bannerTitleFont->Measure(marker);
            const float bob = std::sin(m_time * 3.0f) * 3.0f;
            m_canvas->TextHalo(*m_bannerTitleFont, {p.x - mw * 0.5f, p.y - m_hudFont->LineHeight() - m_bannerTitleFont->LineHeight() + bob}, marker,
                {1.0f, 0.82f, 0.2f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, 2.0f);
        }
    }
    // "Talk to Kyron" (or "Chop down Tree") beside the cursor while hovering someone or something.
    if (hovered >= 0 || hoveredTree >= 0) {
        const std::string text = hovered >= 0 ? "Talk to " + m_npcs[static_cast<std::size_t>(hovered)].name : std::string("Chop down Tree");
        const glm::vec2 at = CursorPixels() + glm::vec2(18.0f, 14.0f);
        const float w = m_hudFont->Measure(text);
        m_canvas->Rect(at - glm::vec2(8.0f, 3.0f), at + glm::vec2(w + 8.0f, m_hudFont->LineHeight() + 3.0f), {0.06f, 0.05f, 0.04f, 0.8f}, 6.0f, 1.0f,
            {0.5f, 0.4f, 0.25f, 0.9f});
        m_canvas->Text(*m_hudFont, at, text, {1.0f, 0.86f, 0.45f, 1.0f});
    }
    m_canvas->End();
}

void MiravelleClient::SetDestination(const glm::vec3& point, bool showMarker)
{
    m_destination = point;
    if (showMarker) {
        m_clickMarker.Show(point, *m_scene->collision);
        m_holdTimer = 0.0f;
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
        return;
    }
    m_plannedFor = *m_destination;
    const Uint64 start = SDL_GetPerformanceCounter();
    const Pathfinder::Result result = m_pathfinder->FindPath(m_player.position, *m_destination);
    m_route.assign(result.waypoints.begin(), result.waypoints.end());
    m_routeReachesGoal = result.reachedGoal;
    m_planDistance = glm::distance(glm::vec2(m_player.position.x, m_player.position.z), glm::vec2(m_destination->x, m_destination->z));
    MV_DEBUG("Route: {} waypoints{} ({:.1f} ms)", m_route.size(), result.reachedGoal ? "" : ", goal unreachable",
        static_cast<double>(SDL_GetPerformanceCounter() - start) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency()));
}

bool MiravelleClient::MoveToCursor(bool showMarker)
{
    const glm::vec2 pixel = CursorPixels();
    Window& window = GetWindow();

    // Clicking the minimap walks toward that spot on the map.
    if (auto onMap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {m_player.position.x, m_player.position.z})) {
        const glm::vec2 t = *onMap;
        m_talkTarget = -1;
        SetDestination(glm::vec3(t.x, m_scene->collision->GroundHeight(t.x, t.y, 1000.0f, 0.0f), t.y), showMarker);
        return true;
    }
    if (showMarker) { // a fresh click (not steering with the button held) can pick an NPC
        if (const int npc = PickNpc(pixel); npc >= 0) {
            StopChopping();
            TalkTo(npc);
            return true;
        }
        if (const int tree = PickTree(pixel); tree >= 0) {
            m_talkTarget = -1;
            GoChop(tree);
            return true;
        }
    }
    StopChopping(); // walking off somewhere else
    if (auto hit = PickWorld(pixel)) {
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
        if (const std::string marker = QuestMarkerFor(npc); !marker.empty()) {
            m_minimap->questMarkers.push_back({{npc.position.x, npc.position.z}, marker == "?"});
        }
    }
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
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + 8.0f);

    m_canvas->Begin(screenWidth, GetWindow().PixelHeight());
    m_canvas->Rect(at - glm::vec2(10.0f, 3.0f), at + glm::vec2(width + 10.0f, m_hudFont->LineHeight() + 3.0f), {0.06f, 0.05f, 0.04f, 0.72f}, 9.0f, 1.0f,
        {0.5f, 0.4f, 0.25f, 0.9f});
    m_canvas->TextFit(*m_hudFont, at, text, {1.0f, 0.86f, 0.45f, 1.0f}, width + 1.0f);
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
    // While the map is open it gets first say over input.
    if (m_worldMap->IsOpen() && m_worldMap->HandleEvent(event, window.PixelScale())) {
        return;
    }
    // The menu bar in the corner.
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && !m_worldMap->IsOpen() &&
        m_menuBar->Contains(CursorPixels())) {
        const std::string button = m_menuBar->ButtonAt(CursorPixels());
        if (button == "quests") {
            ToggleQuestJournal();
        } else if (button == "bag") {
            ToggleBag();
        } else if (button == "skills") {
            ToggleSkills();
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
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && m_journal->HandleClick(CursorPixels(), m_quests)) {
            return;
        }
        if (event.type == SDL_EVENT_MOUSE_WHEEL && m_journal->Contains(CursorPixels())) {
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) {
            m_journal->Close();
            return;
        }
    }
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event.button.button == SDL_BUTTON_RIGHT) {
            window.SetMouseCaptured(true); // turn the camera while held
            m_snappingNorth = false;
        } else if (event.button.button == SDL_BUTTON_LEFT && m_mode == CameraMode::Player) {
            const glm::vec2 pixel = CursorPixels();
            // Clicks on the dialogue box move the conversation on.
            if (m_dialogue->Contains(pixel)) {
                m_dialogue->Advance();
                break;
            }
            if (m_minimap->HitsNorthMarker(pixel, window.PixelWidth(), window.PixelHeight())) {
                m_snappingNorth = true; // the compass: turn the camera to face north
                break;
            }
            const bool onMinimap = m_minimap->ScreenToWorld(pixel, window.PixelWidth(), window.PixelHeight(), {}).has_value();
            if (MoveToCursor(true)) {
                m_holdingMove = !onMinimap && m_talkTarget < 0 && m_talkingTo < 0 && m_chopTarget < 0 && m_choppingTree < 0;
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
        } else if (event.button.button == SDL_BUTTON_LEFT) {
            m_holdingMove = false;
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (window.IsMouseCaptured()) {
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
            } else if (m_bagWindow->IsOpen() || m_skillsWindow->IsOpen()) {
                m_bagWindow->Close();
                m_skillsWindow->Close();
            } else if (m_mode == CameraMode::Player) {
                ToggleSettings();
            }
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

void MiravelleClient::OnUpdate(float deltaSeconds)
{
    m_time += deltaSeconds;

    UpdateNetwork(deltaSeconds);
    if (m_mode == CameraMode::Player) {
        UpdatePlayer(deltaSeconds);
    } else {
        UpdateFlyCamera(deltaSeconds);
    }
    m_jumpQueued = false;
    m_clickMarker.Update(deltaSeconds);
    m_waypointMarker.Update(deltaSeconds);
    UpdateNpcs(deltaSeconds);
    UpdateRemoteCharacters(deltaSeconds);
    UpdateGathering(deltaSeconds);
    UpdateQuestObjectives();

    m_worldMap->Update(deltaSeconds, {m_player.position.x, m_player.position.z});
    UpdateWaypoint();
    GetWindow().SetTextInput(m_worldMap->WantsTextInput());

    UpdateFireLights(*m_scene, m_time);
    UpdateTitle(deltaSeconds);
}

void MiravelleClient::UpdatePlayer(float deltaSeconds)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);

    // Arrow keys orbit the camera: left/right turn, up/down tilt. (They pan the map while it's open.)
    if (!m_worldMap->IsOpen()) {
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

    // Holding the button steers continuously toward the cursor; refresh the ring now and then.
    if (m_holdingMove) {
        m_holdTimer += deltaSeconds;
        if (MoveToCursor(false) && m_holdTimer > 0.35f && glm::distance(*m_destination, m_clickMarker.Position()) > 1.5f) {
            m_clickMarker.Show(*m_destination, *m_scene->collision);
        }
    }

    m_replanTimer += deltaSeconds;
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
    if (m_route.empty() && m_destination && !m_holdingMove) {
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
    m_playerModel.Animate(speed, m_player.grounded, deltaSeconds);

    m_orbitCamera.Update(PlayerDrawPosition() + glm::vec3(0.0f, 1.62f, 0.0f), deltaSeconds, &tutorial::TerrainHeight);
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

    std::vector<DrawItem> items;
    items.push_back({&m_scene->mesh, glm::mat4(1.0f)});

    if (m_mode == CameraMode::Fly) {
        view.view = m_flyCamera.View();
        view.projection = m_flyCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_flyCamera.Position();
    } else {
        view.view = m_orbitCamera.View();
        view.projection = m_orbitCamera.Projection(window.AspectRatio());
        view.cameraPosition = m_orbitCamera.Position();
    }
    m_lastViewProj = view.projection * view.view;

    // In first person, hide the body so it doesn't block the view (it still casts a shadow).
    const bool firstPerson = m_mode == CameraMode::Player && m_orbitCamera.IsFirstPerson();
    const std::size_t firstCharacterItem = items.size();
    m_playerModel.AppendDrawItems(PlayerDrawPosition(), m_playerYaw, items);
    for (std::size_t i = firstCharacterItem; i < items.size(); ++i) {
        items[i].visible = !firstPerson;
    }
    m_clickMarker.AppendDrawItems(items);
    m_waypointMarker.AppendDrawItems(items, m_player.position);
    for (const Npc& npc : m_npcs) {
        npc.model->AppendDrawItems(npc.position, npc.yaw, items);
    }
    AppendRemoteDrawItems(items);
    for (const ChoppableTree& tree : m_trees) {
        tree.AppendDrawItems(items);
    }

    // Shadows follow whatever we're looking at.
    m_scene->lighting.shadowCenter = m_mode == CameraMode::Fly ? m_flyCamera.Position() + m_flyCamera.Forward() * 40.0f : m_player.position;

    m_renderer->Render(view, m_scene->lighting, items);

    std::optional<glm::vec2> destination;
    if (m_destination) {
        destination = glm::vec2(m_destination->x, m_destination->z);
    }
    if (m_mode == CameraMode::Player) {
        // The map turns with the camera, unless the player wants north always up.
        m_minimap->upDirection = m_settings.rotateMinimap ? m_orbitCamera.FlatForward() : glm::vec2(0.0f, 1.0f);
    }
    if (m_worldMap->IsOpen()) {
        m_worldMap->Draw(*m_canvas, view.width, view.height, m_playerYaw, destination, m_time);
    } else {
        m_minimap->Draw(view.width, view.height, {m_player.position.x, m_player.position.z}, m_playerYaw, destination, m_time);
        DrawWaypointHud(view.width);
        DrawRemoteLabels(view.width, view.height);
        DrawNpcLabels(view.width, view.height);
        DrawConnectionStatus(view.width, view.height);
        DrawQuestHud(view.width, view.height);
        DrawExperienceBar(view.width, view.height);
        DrawMessages(view.width, view.height);
        m_menuBar->Find("quests")->active = m_journal->IsOpen();
        m_menuBar->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_time);
        DrawSidePanels(view.width, view.height);
        DrawQuestLogHint(view.width, view.height);
        m_journal->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_quests);
        m_menuBar->Find("settings")->active = m_settingsWindow->IsOpen();
        m_settingsWindow->Draw(*m_canvas, view.width, view.height, CursorPixels(), m_settings);
        m_dialogue->Draw(*m_canvas, view.width, view.height, CursorPixels());
    }
}

void MiravelleClient::OnShutdown()
{
    MV_INFO("Client shutting down");
    m_net.Shutdown();
    m_minimap.reset();
    m_scene.reset();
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
