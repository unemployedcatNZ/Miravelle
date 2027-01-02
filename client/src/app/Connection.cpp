#include "miravelle/engine/ClientProfile.h"
#include "app/MiravelleClient.h"

#include "ui/Theme.h"

#include "miravelle/shared/Log.h"
#include "miravelle/shared/world/TutorialTerrain.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <string>
#include <utility>

// Online play: joining the world server, hearing from it, and predicting our own movement.
namespace mv {

namespace {

constexpr float kCorrectionEaseRate = 10.0f; // how quickly a server correction is eased away (per second)
const glm::vec4 kNoticeColor{0.75f, 0.85f, 1.0f, 1.0f};

} // namespace

double MiravelleClient::WorldClock() const
{
    if (!PlayingOffline()) {
        if (const auto clock = m_net.WorldClock(LocalClock())) return *clock;
    } else if (m_options.timeOfDay) {
        // --time holds the sky at an hour. People start from it, and carry on.
        return worldclock::AtHour(worldclock::Now() - m_time, *m_options.timeOfDay * 24.0) + m_time;
    }
    return worldclock::Now();
}

float MiravelleClient::TimeOfDay() const { return m_options.timeOfDay ? *m_options.timeOfDay : worldclock::TimeOfDay(WorldClock()); }

double MiravelleClient::LocalClock()
{
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point start = Clock::now();
    return std::chrono::duration<double>(Clock::now() - start).count();
}

void MiravelleClient::StartNetwork()
{
    m_rules.spawn = m_scene->spawnPosition;
    m_rules.killHeight = tutorial::kDrownHeight;
    m_worldHash = m_treeField.WorldHash(m_scene->collision->ShapesHash());
    if (PlayingOffline()) {
        MV_INFO("Playing offline");
        return;
    }
    if (m_options.guest) {
        NetSession::Settings settings;
        settings.worldHash = m_worldHash;
        settings.host = m_options.serverHost;
        settings.port = m_options.serverPort;
        settings.name = m_options.name;
        settings.known = &m_knownServers;
        MV_INFO("Joining the world server at {}:{} as a guest", settings.host, settings.port);
        m_net.Start(settings);
        return;
    }
    ShowAccountScreens();
    if (m_options.sampleCharacters) {
        m_accountScreen->ShowCharacters({{1, "Charlie", game::Appearance{false, 1, 0}.Pack(), 4}, {2, "Maren", game::Appearance{true, 3, 2}.Pack(), 2},
            {3, "Tobin", game::Appearance{false, 4, 4}.Pack(), 1}});
    }
    if (!m_options.loginEmail.empty()) {
        m_accountScreen->SetEmail(m_options.loginEmail);
        m_accountScreen->SetBusy(true);
        m_login.LogIn(m_options.loginHost, m_options.loginPort, &m_knownServers, false, m_options.loginEmail, m_options.loginPassword);
    }
}

void MiravelleClient::ClearWorldActions()
{
    m_editLayout.reset();
    m_dragPanel = nullptr;
    GetWindow().SetMouseCaptured(false);
    SDL_SetCursor(SDL_GetDefaultCursor());
    m_cursorKind = 0;
    m_rightDragged = -1.0f; // ignore the release of a pre-disconnect press
    m_holdingMove = m_jumpQueued = m_snappingNorth = false;
    m_destination.reset();
    m_route.clear();
    m_clickMarker = {};
    m_predictor.Reset();
    m_drawOffset = {};
    m_logoutMenu->Close();
    m_remoteCharacters.clear();
    m_creatureViews.clear();
    m_goblinModels.clear();
    m_ground.items.clear();
    m_lootWindow->Hide();
    m_lootTarget = m_pickUpTarget = m_hoveredCreature = m_hoveredCorpse = 0;
    m_examineTarget.clear();
    m_selectedNpc = -1;
    m_selectedPlayer = 0;
    m_playerModel.SetTalking(false);
    m_globalCooldown = 0;
    m_spellCooldowns.clear();
    m_playerModel.SetSwingingSword(false);
    m_playerModel.SetSwingingPickaxe(false);
    m_bolts.clear();
    m_bursts.clear();
    m_floaters.clear();
    m_speech.clear();
    m_creatureSpeech.clear();
    m_npcSpeech.clear();
    m_overheard.reset();
    m_banners.clear();
    m_bannerTime = 0;
    m_messages.clear();
    m_progressText.clear();
    m_progressTime = 1000.0f;
    m_chat->Close();
    m_chat->TakeSent();
    InterruptActivities(game::ActivityChange::Reset);
    m_dialogue->Close();
    m_talkingTo = m_talkTarget = m_gateTarget = -1;
    m_selected = 0;
    m_gatesSynced = false;
    m_journal->Close();
    m_journal->TakeAbandoned();
    m_reportWindow->TakeSubmitted();
    m_staffWindow->TakeUpdate();
    m_staffWindow->TakeRefresh();
    m_reportWindow->Close();
    m_staffWindow->Close();
    m_reportsFetched = false;
    m_bagWindow->CloseMenu();
    m_bagWindow->Close();
    m_bankWindow->Close();
    m_skillsWindow->Close();
    m_characterWindow->Close();
    m_settingsWindow->Close();
    if (m_worldMap->IsOpen()) ToggleWorldMap();
}

void MiravelleClient::UpdateNetwork(float deltaSeconds)
{
    const double now = LocalClock();
    const auto beforePoll = m_net.GetStatus();
    NetSession::Events events = m_net.Poll(now, glm::vec2(m_player.position.x, m_player.position.z));
    if (events.lostConnection || (beforePoll != m_net.GetStatus() && m_net.GetStatus() == NetSession::Status::Refused)) {
        ClearWorldActions();
    }
    // A final packet and a disconnect can arrive in the same poll. Never
    // reopen a window or replay movement from the interrupted connection.
    if (!m_net.Joined()) return;
    for (std::string& notice : events.notices) {
        ShowMessage(std::move(notice), m_net.GetStatus() == NetSession::Status::Refused ? glm::vec4(1.0f, 0.6f, 0.5f, 1.0f) : kNoticeColor);
    }

    if (events.welcome) {
        profile::Mark("world_admission");
        const net::Welcome& welcome = *events.welcome;
        // The server decides where we are.
        if (glm::distance(welcome.state.position, m_player.position) > 0.5f) {
            m_destination.reset();
            m_route.clear();
        }
        m_player = welcome.state;
        m_characterName = welcome.name;
        m_characterRole = welcome.role;
        m_lastWeatherTime = -1;
        if (welcome.resumed) {
            m_playerYaw = welcome.yaw;
        }
        m_predictor.Reset(welcome.lastSequence);
        m_drawOffset = glm::vec3(0.0f);
        if (!welcome.resumed && !m_devSetup.Empty()) {
            m_net.SendDevSetup(m_devSetup); // only --dev servers accept these
        }
    }

    // The server's word on our character and the trees replaces whatever we had.
    if (events.progress) {
        m_character = std::move(*events.progress);
    }
    if (events.felledTrees) {
        for (std::uint32_t i = 0; i < GatherCount(); ++i) {
            m_treeField.SetStanding(i);
            if (IsRock(static_cast<int>(i))) {
                RockAt(static_cast<int>(i)).SetBroken(false);
            } else {
                m_trees[i].SetFelled(false);
            }
        }
        for (const std::uint32_t tree : *events.felledTrees) {
            if (tree < GatherCount()) {
                m_treeField.Fell(tree);
                if (IsRock(static_cast<int>(tree))) {
                    RockAt(static_cast<int>(tree)).SetBroken(true);
                } else {
                    m_trees[tree].SetFelled(true);
                }
            }
        }
    }
    if (events.creatures && m_net.Joined()) {
        ApplyCreatures(*events.creatures);
    }
    for (net::LootContents& loot : events.loot) ShowLoot(loot.creature, std::move(loot.items));
    if (events.ground) {
        m_ground.items = std::move(*events.ground);
    }
    if (events.openGates) {
        SetGates(*events.openGates, !m_gatesSynced);
        m_gatesSynced = true;
    }
    ApplyGameEvents(events.gameEvents);
    if (events.reports) m_staffWindow->SetReports(std::move(events.reports->reports));
    for (const net::ChatLine& line : events.chat) {
        if (line.channel == net::ChatChannel::Say) {
            Hear(line.from, line.text);
        } else {
            m_chat->AddLine(line.from, line.text, ChatBox::Kind::System, m_time);
        }
    }

    if (events.playerState && m_net.Joined()) {
        const glm::vec3 before = m_player.position;
        const net::Predictor::Correction correction =
            m_predictor.Reconcile(*events.playerState, m_player, *m_scene->collision, m_rules, m_motor);
        if (correction.applied) {
            if (correction.teleported) {
                m_drawOffset = glm::vec3(0.0f);
                if (glm::distance(before, m_player.position) > net::Predictor::kSnapDistance) {
                    MV_INFO("The server moved us to {:.1f}, {:.1f}", m_player.position.x, m_player.position.z);
                    FaceSpawn();
                }
            } else {
                m_drawOffset += correction.offset;
                if (glm::length(correction.offset) > 0.05f) {
                    MV_DEBUG("Server corrected us by {:.2f} m", glm::length(correction.offset));
                }
            }
        }
    }
    m_drawOffset *= std::exp(-deltaSeconds * kCorrectionEaseRate);

    m_net.SendMovement(now, m_predictor.Pending());
}

void MiravelleClient::MovePlayer(const MoveInput& input, float deltaSeconds)
{
    if (WorldPaused()) return;
    if ((input.jump || glm::length(input.direction) > 0.0f) && (m_choppingTree >= 0 || m_smelting || m_fishing || m_cooking)) {
        InterruptActivities(game::ActivityChange::Move);
    }
    if (PlayingOffline()) {
        StepCharacter(m_player, input, *m_scene->collision, deltaSeconds, m_motor);
        // Fell off a bluff into the sea: back to the start.
        if (m_player.position.y < m_rules.killHeight) {
            MV_INFO("Fell into the sea; respawning");
            Respawn();
        }
        // Sent across the sea (the server does the same online).
        const glm::vec2 here(m_player.position.x, m_player.position.z);
        if (const std::optional<glm::vec2> to = game::WrongLand(m_character, here, {m_rules.spawn.x, m_rules.spawn.z})) {
            m_player = CharacterState{};
            m_player.position = glm::vec3(to->x, m_scene->collision->GroundHeight(to->x, to->y, 1000.0f, 0.0f), to->y);
            m_drawOffset = glm::vec3(0.0f);
            FaceSpawn();
        }
        return;
    }

    // Online: move now, and keep each step to send to the server and to replay when it answers.
    net::MoveCommand command;
    command.direction = input.direction;
    command.speed = input.speed;
    command.yaw = m_playerYaw;
    const glm::vec3 before = m_player.position;
    float remaining = deltaSeconds;
    bool first = true;
    while (remaining > 1e-6f) {
        command.deltaSeconds = std::min(remaining, net::kMaxCommandSeconds);
        command.jump = input.jump && first;
        m_predictor.Step(m_player, command, *m_scene->collision, m_rules, m_motor);
        remaining -= command.deltaSeconds;
        first = false;
    }
    if (glm::distance(before, m_player.position) > net::Predictor::kSnapDistance) {
        MV_INFO("Fell into the sea; respawning");
        m_drawOffset = glm::vec3(0.0f);
        FaceSpawn();
    }
}

void MiravelleClient::DrawConnectionStatus(int screenWidth, int screenHeight)
{
    if (!m_hudFont || PlayingOffline() || m_inAccountScreens) {
        return;
    }
    if (WorldPaused()) {
        const auto status = m_net.GetStatus();
        const std::string title = status == NetSession::Status::Refused ? "Unable to continue" :
            status == NetSession::Status::Synchronizing ? "Loading character..." :
            status == NetSession::Status::Reconnecting ? "Reconnecting..." : "Connecting to the world...";
        const std::string detail = status == NetSession::Status::Refused ? m_net.RefusedReason() :
            "Waiting for the server. Your controls are paused.";
        const glm::vec2 centre(screenWidth * 0.5f, screenHeight * 0.5f);
        const float width = std::min(480.0f, screenWidth - 24.0f);
        const auto lines = ChatBox::WrapText(*m_hudFont, detail, width - 40.0f);
        const float line = m_hudFont->LineHeight();
        const glm::vec2 half(width * 0.5f, 76.0f + lines.size() * line * 0.5f);
        m_canvas->Begin(screenWidth, screenHeight);
        ui::DrawGreatWindow(*m_canvas, centre * 2.0f, 1.0f);
        m_canvas->Rect({0, 0}, centre * 2.0f, ui::WithAlpha(ui::kBackdrop, 0.6f));
        ui::WindowFrame(*m_canvas, centre - half, centre + half, ui::kCobalt, "sun");
        float y = centre.y - half.y + 34.0f;
        ui::TextCentred(*m_canvas, *m_hudFont, {centre.x, y}, title, ui::kAccent);
        y += 32.0f;
        for (const auto& row : lines) {
            ui::TextCentred(*m_canvas, *m_hudFont, {centre.x, y}, row, ui::kText);
            y += line;
        }
        m_returnMin = {centre.x - 138.0f, centre.y + half.y - 62.0f};
        m_returnMax = m_returnMin + glm::vec2(276, 40);
        ui::Button(*m_canvas, *m_hudFont, m_returnMin, m_returnMax,
            m_login.Connected() ? "Character selection (Esc)" : "Return to login (Esc)", CursorPixels());
        m_canvas->End();
        return;
    }
    const auto text = std::format("Online  {} ms", m_net.PingMs());
    const glm::vec4 dot{0.45f, 0.85f, 0.4f, 1.0f};
    // Under the minimap, below where the waypoint line goes.
    m_canvas->Begin(screenWidth, screenHeight);
    const glm::vec2 mapMin = m_minimap->ScreenMin(screenWidth);
    const glm::vec2 mapMax = m_minimap->ScreenMax(screenWidth);
    const float width = m_hudFont->Measure(text) + 18.0f;
    const glm::vec2 at((mapMin.x + mapMax.x) * 0.5f - width * 0.5f, mapMax.y + ClockSpace() + 22.0f + m_hudFont->LineHeight());
    const float mid = at.y + m_hudFont->LineHeight() * 0.5f;
    const glm::vec2 pMin(at.x - 12.0f, at.y - 5.0f), pMax(at.x + width + 12.0f, at.y + m_hudFont->LineHeight() + 5.0f);
    m_canvas->Rect(pMin, pMax, ui::kPanel, (pMax.y - pMin.y) * 0.5f, 1.0f, ui::kBorder);
    m_canvas->Rect({at.x, mid - 4.0f}, {at.x + 8.0f, mid + 4.0f}, dot, 4.0f);
    m_canvas->Text(*m_hudFont, at + glm::vec2(18.0f, 0.0f), text, ui::kTextDim);
    m_canvas->End();
}

} // namespace mv
